#!/usr/bin/env python3
"""Builds the opening book of the engine (Opening_Book.txt) from the games of Download_Games.txt.

The games are grouped by position, so the same position reached by two orders of moves is only there once.
A move is kept when it has been played in enough games, and when Stockfish doesn't find it clearly bad.
Its weight is 2 points for each win and 1 for each draw of the side that plays it : the moves played often
and with good results are chosen more often by the engine.

One line for each position : <pieces> <side to play> <castling rights> <move> <weight> <move> <weight> ...

usage : python3 build_opening_book.py [--min-games 3] [--max-plies 20] [--max-loss 50] [--nodes 40000]
"""
import argparse
import json
import subprocess
import tempfile
import time
from collections import defaultdict
from pathlib import Path

FOLDER = Path(__file__).resolve().parent
POINTS_OF_WHITE = {"1-0": 2, "1/2-1/2": 1, "0-1": 0}
# a position already worse than that for the side that has just played is left to the search
WORST_SCORE = -100

START_POSITION = "RNBQKBNR" + "P" * 8 + "." * 32 + "p" * 8 + "rnbqkbnr"
BISHOP_STEPS = [(1, 1), (1, -1), (-1, 1), (-1, -1)]
ROOK_STEPS = [(1, 0), (-1, 0), (0, 1), (0, -1)]
KNIGHT_STEPS = [(1, 2), (2, 1), (-1, 2), (-2, 1), (1, -2), (2, -1), (-1, -2), (-2, -1)]
# for each piece : its steps, and if it can repeat them
PIECE_STEPS = {"N": (KNIGHT_STEPS, False), "K": (BISHOP_STEPS + ROOK_STEPS, False), "B": (BISHOP_STEPS, True),
               "R": (ROOK_STEPS, True), "Q": (BISHOP_STEPS + ROOK_STEPS, True)}
# the castling rights lost when a move leaves or reaches one of these squares
CASTLING_SQUARES = {4: "KQ", 0: "Q", 7: "K", 60: "kq", 56: "q", 63: "k"}


def square_name(square):
    return "abcdefgh"[square % 8] + str(square // 8 + 1)


def reachable_squares(squares, square, piece):
    """Squares a piece (other than a pawn) attacks from a square."""
    steps, is_sliding = PIECE_STEPS[piece]
    for file_step, rank_step in steps:
        file, rank = square % 8 + file_step, square // 8 + rank_step
        while 0 <= file < 8 and 0 <= rank < 8:
            yield file + 8 * rank
            if squares[file + 8 * rank] != "." or not is_sliding:
                break
            file, rank = file + file_step, rank + rank_step


def is_attacked(squares, square, by_white):
    for piece in PIECE_STEPS:
        attacker = piece if by_white else piece.lower()
        if any(squares[other] == attacker for other in reachable_squares(squares, square, piece)):
            return True
    file, rank = square % 8, square // 8 + (-1 if by_white else 1)
    pawn = "P" if by_white else "p"
    return 0 <= rank < 8 and any(0 <= f < 8 and squares[f + 8 * rank] == pawn for f in (file - 1, file + 1))


class Position:
    """A position of a game, only with what is needed to read the moves in algebraic notation."""

    def __init__(self):
        self.squares = list(START_POSITION)
        self.is_white_playing = True
        self.castling = "KQkq"
        self.en_passant = None

    def name(self):
        """The start of a FEN. The en passant square isn't there : the engine checks that the move is legal."""
        ranks = []
        for rank in range(7, -1, -1):
            text, empty = "", 0
            for piece in self.squares[8 * rank:8 * rank + 8] + ["end"]:
                if piece == ".":
                    empty += 1
                    continue
                text += (str(empty) if empty else "") + ("" if piece == "end" else piece)
                empty = 0
            ranks.append(text)
        return f"{'/'.join(ranks)} {'w' if self.is_white_playing else 'b'} {self.castling or '-'}"

    def _find_move(self, text):
        """Start and end squares of a move, and the squares of the board after it."""
        white = self.is_white_playing
        if text in ("O-O", "O-O-O"):
            king = 4 if white else 60
            rook, rook_to, king_to = (king + 3, king + 1, king + 2) if text == "O-O" else (king - 4, king - 1, king - 2)
            after = self.squares[:]
            after[king_to], after[rook_to] = after[king], after[rook]
            after[king] = after[rook] = "."
            return king, king_to, after
        if "=" in text:
            raise ValueError("promotions aren't handled in the openings")
        piece = text[0] if text[0] in PIECE_STEPS else "P"
        body = text.lstrip("NBRQK").replace("x", "")
        to = "abcdefgh".index(body[-2]) + 8 * (int(body[-1]) - 1)
        origin = body[:-2]  # the file, the rank or both, when several pieces can go there (ex : Nbd2, N1c3)
        moved_piece = piece if white else piece.lower()
        forward = 8 if white else -8
        found = []
        for square in range(64):
            if self.squares[square] != moved_piece or not all(letter in square_name(square) for letter in origin):
                continue
            after = self.squares[:]
            if piece != "P":
                is_possible = to in reachable_squares(self.squares, square, piece)
            elif "x" in text:
                is_possible = to - square - forward in (1, -1) and abs(to % 8 - square % 8) == 1
                if self.squares[to] == ".":
                    is_possible = is_possible and to == self.en_passant
                    after[to - forward] = "."
            else:
                is_double = to - square == 2 * forward and square // 8 == (1 if white else 6)
                is_possible = self.squares[to] == "." and (to - square == forward
                                                           or (is_double and self.squares[square + forward] == "."))
            if not is_possible:
                continue
            after[to], after[square] = moved_piece, "."
            # a pinned piece can't be the one that moved
            if not is_attacked(after, after.index("K" if white else "k"), not white):
                found.append((square, to, after))
        if len(found) != 1:
            raise ValueError(f"{len(found)} pieces found for {text}")
        return found[0]

    def play(self, text):
        """Plays a move in algebraic notation and gives it back in UCI notation."""
        origin, to, after = self._find_move(text.rstrip("+#!?"))
        is_double = self.squares[origin] in "Pp" and abs(to - origin) == 16
        self.en_passant = (origin + to) // 2 if is_double else None
        lost = CASTLING_SQUARES.get(origin, "") + CASTLING_SQUARES.get(to, "")
        self.castling = "".join(letter for letter in self.castling if letter not in lost)
        self.squares = after
        self.is_white_playing = not self.is_white_playing
        return square_name(origin) + square_name(to)


def read_games(path, max_plies):
    """For each position : each move played with its number of games, its points and the position it gives."""
    book = defaultdict(dict)
    paths = {}  # one way to reach each position, for Stockfish
    nb_games = nb_unreadable = 0
    for line in dict.fromkeys(path.read_text().splitlines()):  # a game that is there twice only counts once
        words = line.split()
        if not words or words[-1] not in POINTS_OF_WHITE:
            continue
        nb_games += 1
        points_of_white = POINTS_OF_WHITE[words[-1]]
        position, played = Position(), []
        name = position.name()
        paths.setdefault(name, "")
        for text in words[:-1][:max_plies]:
            is_white = position.is_white_playing
            try:
                move = position.play(text)
            except ValueError:
                nb_unreadable += 1
                break
            played.append(move)
            next_name = position.name()
            paths.setdefault(next_name, " ".join(played))
            entry = book[name].setdefault(move, {"games": 0, "points": 0, "next": next_name})
            entry["games"] += 1
            entry["points"] += points_of_white if is_white else 2 - points_of_white
            name = next_name
    print(f"{nb_games} games read, {nb_unreadable} stopped before the end because a move wasn't understood")
    return book, paths


def score_positions(names, paths, nodes, stockfish, cache_path):
    """Score of each position for the side to play. The scores are kept in a file, so the work can be stopped and resumed."""
    scores = json.loads(cache_path.read_text()) if cache_path.is_file() else {}
    left = [name for name in names if name not in scores]
    if not left:
        return scores
    print(f"{len(left)} positions to score with Stockfish", flush=True)
    start = time.time()
    # one process at the lowest priority, so the machine stays usable
    engine = subprocess.Popen(["nice", "-n", "20", stockfish], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
    engine.stdin.write("setoption name Threads value 1\nsetoption name Hash value 32\n")
    try:
        for index, name in enumerate(left, 1):
            engine.stdin.write(f"position startpos moves {paths[name]}\ngo nodes {nodes}\n")
            score = None
            for line in engine.stdout:
                words = line.split()
                if "score" in words:
                    kind, value = words[words.index("score") + 1:words.index("score") + 3]
                    score = int(value) if kind == "cp" else (10000 if int(value) > 0 else -10000)
                if line.startswith("bestmove"):
                    break
            else:
                raise RuntimeError("Stockfish stopped before the end")
            scores[name] = score
            if index % 500 == 0:
                cache_path.write_text(json.dumps(scores))
                print(f"  {index} / {len(left)} in {time.time() - start:.0f} s", flush=True)
        engine.stdin.write("quit\n")
    finally:
        engine.terminate()
        cache_path.write_text(json.dumps(scores))
    return scores


def main():
    parser = argparse.ArgumentParser(description="Builds the opening book of the engine")
    parser.add_argument("--games", type=Path, default=FOLDER / "Download_Games.txt")
    parser.add_argument("--output", type=Path, default=FOLDER / "Opening_Book.txt")
    parser.add_argument("--min-games", type=int, default=3, help="number of games a move needs to be kept")
    parser.add_argument("--max-plies", type=int, default=20, help="number of half-moves read in each game")
    parser.add_argument("--max-loss", type=int, default=50, help="loss allowed for a move, in hundredths of a pawn")
    parser.add_argument("--nodes", type=int, default=40000, help="nodes searched by Stockfish for each position")
    parser.add_argument("--stockfish", default="stockfish")
    parser.add_argument("--cache", type=Path, help="file of the scores already computed (by default in the temporary folder)")
    arguments = parser.parse_args()
    if arguments.cache is None:
        arguments.cache = Path(tempfile.gettempdir()) / f"opening_book_scores_{arguments.nodes}.json"

    book, paths = read_games(arguments.games, arguments.max_plies)
    # a move that never brought a point has no weight, it's left out too
    kept = {name: {move: entry for move, entry in moves.items() if entry["games"] >= arguments.min_games and entry["points"] > 0}
            for name, moves in book.items()}
    kept = {name: moves for name, moves in kept.items() if moves}
    names = dict.fromkeys(name for position, moves in kept.items() for name in [position] + [e["next"] for e in moves.values()])
    scores = score_positions(names, paths, arguments.nodes, arguments.stockfish, arguments.cache)

    lines, nb_moves, removed = [], 0, []
    for name, moves in kept.items():
        good = {}
        for move, entry in moves.items():
            score_after = -scores[entry["next"]]
            loss = scores[name] - score_after
            if loss > arguments.max_loss or score_after < WORST_SCORE:
                removed.append((loss, score_after, entry["games"], paths[name], move))
            else:
                good[move] = entry["points"]
        if good:
            nb_moves += len(good)
            ordered = sorted(good.items(), key=lambda item: (-item[1], item[0]))
            lines.append(name + "".join(f" {move} {weight}" for move, weight in ordered))
    arguments.output.write_text("\n".join(sorted(lines)) + "\n")
    print(f"{len(lines)} positions and {nb_moves} moves written, {len(removed)} moves removed after the check")
    for loss, score_after, games, path, move in sorted(removed, key=lambda item: -item[2])[:10]:
        print(f"  removed : {path} | {move} ({games} games, loss {loss}, score {score_after})")


if __name__ == "__main__":
    main()
