## Folder containing the functions that make the AI search and play

This folder chooses the move to play. It takes the position from the [Game_Treatment](../Game_Treatment/) folder _(the bitboards, the log, the color to play)_ and answers with a move : one of the opening book when the game is still in it, the result of the search otherwise.

#### Table of contents
* [Path tree](#path-tree)
* [How a move is chosen](#how-a-move-is-chosen)
* [Iterative deepening](#iterative-deepening)
* [The search](#the-search)
* [Quiescence search](#quiescence-search)
* [Draw detection](#draw-detection)
* [Transposition table](#transposition-table)
* [Move ordering](#move-ordering)
* [Evaluation](#evaluation)
* [Opening book](#opening-book)
* [Using the search from another program](#using-the-search-from-another-program)
* [Limitations](#limitations)


## Path tree
```
Alpha_Beta/
├── Data/ # the files of the opening book : the downloaded games, the program that makes the book from them, and the book (Opening_Book.txt, the only file read by the engine)
│
├── AI # the function that makes the AI play : a move of the opening book if there is one, the search otherwise
│
├── Evaluation # the evaluation of a position, the heuristic used at the end of the search tree
│
├── Move_Ordering # ordering the moves so the ones most likely to be the best are searched first, which improves the alpha-beta pruning
│
├── Openings # loading the opening book and choosing a move in it
│
├── Pieces_Squares_Tables # the tables that give the preferred squares of each piece (depending on the game phase)
│
├── Pre_Computed_Data # the data computed once at the start : distances between the squares, pawn shield squares of each king square
│
├── Transposition_Table # the Zobrist keys and the table that stores the positions already searched with their value
│
└── Search # the search algorithms : iterative deepening, alpha-beta pruning, quiescence search, extensions, reductions, draw detection
```


## How a move is chosen
`make_AI_play` _(AI.c)_ is the entry point :

1. `get_move_from_book` looks for a move in the opening book. If there is one, it's played at once
2. Otherwise `run_iterative_deepening` searches the position until the time is over
3. The move is made on the board with `make_move_AI`, and the bitboards are added to the log of the bitboards
4. When no move is found _(checkmate or stalemate)_, the selected move stays null and nothing is played

The UCI program calls `get_move_from_book` and `run_iterative_deepening` directly, because it answers with the move and lets the other program play it.


## Iterative deepening
`run_iterative_deepening` searches at depth 1, then 2, then 3, ... :

* **Only a completed depth counts.** When the time ends in the middle of a depth, its result is thrown away and the move of the previous depth is played. So the move played always comes from a full search
* **Each depth prepares the next one** : the best moves it found are in the transposition table and are tried first at the next depth, which makes the whole thing faster than searching the last depth directly
* **Aspiration window** : from the depth 4, the search starts with a window of 0.30 pawn on each side of the score of the previous depth. A small window cuts more branches. When the score is outside of it, the side concerned is opened and the depth is searched again
* **The search stops early** when a mate is found _(a score above `IMMEDIATE_MATE_SCORE - 1000`)_ or when `forced_max_depth` is reached
* **Backup** : if not even the depth 1 is completed in time, a depth 1 search is run without time limit, so there is always a move to play
* **Time** : `think_time_limit` is `forced_think_time_in_ms` when it's set _(the UCI program always sets it)_, otherwise `choose_think_time`. The clock is only read once every 1024 nodes, because reading it at every node costs time. `is_search_stop_requested` stops the search from another thread


## The search
`Search(ply_remaining, ply_from_root, alpha, beta, nb_extensions)` is a **negamax** : the score is always seen from the side to play, and the score of a move is the opposite of the score of the position it gives to the opponent. The **alpha-beta pruning** is fail-hard : the function never returns a value outside of `[alpha, beta]`.

At each node, in this order :

1. **Stop** if the time is over
2. **Mate distance pruning** : a mate already found closer to the root can't be beaten here, the window is tightened and the node is left if it becomes empty
3. **Draw** : a position repeated or 50 moves without capture or pawn move gives 0 _(see below)_
4. **Transposition table** : if the position was already searched at least as deep and its value can be used in the current window, it's returned at once
5. **Depth reached** : the quiescence search takes over
6. **Null move pruning** _(see below)_
7. **Generation of the legal moves.** No move means checkmate `-(IMMEDIATE_MATE_SCORE - ply_from_root)` if the king is in check, stalemate `0` otherwise
8. **Score of the moves**, with the move of the transposition table first
9. **Loop on the moves** : the best move left is picked, made, searched, undone
10. **Storing** the result in the transposition table

At the root, the value of the transposition table isn't used, because a move is needed and not only a score.

#### Null move pruning
The opponent is allowed to play twice in a row _(`make_null_move`)_, and the position is searched less deep _(`2 + ply_remaining / 4` half-moves less)_. If it's still at least beta, a real move would be even better, so the node is cut.

* It's only tried with a window of one point, at least 3 half-moves left and an evaluation already at least beta, and never two times in a row
* It's not tried in check, nor when the side to play only has its king and its pawns
* **Zugzwang** : in some positions, passing would be better than any legal move, and the test is wrong. From 6 half-moves left _(`NULL_MOVE_VERIFICATION_DEPTH`)_, the cut is checked again with the real moves. It costs 0.5 % more nodes on the bench, and it's what finds `Rf1` in `8/8/p1p5/1p5p/1P5p/8/PPP2K1p/4R1rk w - - 0 1`

#### In the loop on the moves
* **Extension** : the move is searched one half-move deeper when it gives check, or when a pawn arrives on the 7th rank _(the 2nd for black)_. A line can't be extended more than 16 times _(`MAX_NUMBER_OF_EXTENSIONS`)_, so the search always ends
* **Principal variation search** : the first move is expected to be the best one, so it's the only one searched at once with the full window. The others only have to say « better than alpha or not », with a window of one point `[-alpha-1, -alpha]`. One that is better is searched again with the full window
* **Late move reductions** : a quiet move that isn't extended, comes after the first 3 moves and has at least 3 half-moves left is first searched less deep. The reduction is `0.75 + log(depth) × log(place in the list) / 2.25`, one less when the window is open or for a killer move, and up to two more or less with the history of the move. If it's better than alpha, it's searched again without the reduction
* **Beta cutoff** : when a move scores at least beta, the opponent won't allow this position, the other moves aren't searched. The move is stored in the table as a `BETA_CUT`, and a quiet move is remembered for the [move ordering](#move-ordering)
* **New best move** : when a move scores above alpha, alpha is raised and the move becomes the best of the position. At the root, it becomes the move of the depth

#### Mate scores
A mate is worth `IMMEDIATE_MATE_SCORE - ply_from_root` _(100 000 minus the number of half-moves from the root)_. A mate in 1 is worth more than a mate in 3, so the engine goes for the fastest mate and delays the one it suffers as much as it can.

#### Counters
`search_statistics` counts the nodes, the quiescence nodes, the hits in the transposition table, the beta cutoffs and the ones made by the first move tried. They are reset at each search and shown by the `bench` command of the UCI program.


## Quiescence search
Stopping the search at a fixed depth gives wrong scores in the middle of an exchange : the queen that has just captured a pawn looks like a pawn won, when it's taken back on the next move. `Quiescience_Search` continues until the position is quiet :

1. The position is evaluated : this « stand pat » score is what the side to play gets if it captures nothing. If it's already at least beta, the node is cut
2. Only the captures are generated, and the best ones are searched first
3. **The captures that lose material are skipped** _(`get_exchange_score`, see [Move ordering](#move-ordering))_
4. **The captures that can't be enough are skipped** : when the evaluation, plus the captured piece, plus 2 pawns _(`QUIESCENCE_MARGIN`)_ is still under alpha
5. Each capture left is made, searched with the same function, undone, with the same alpha-beta pruning
6. There is no depth limit : it ends because the number of pieces to capture is limited

It doesn't use the transposition table, and it doesn't look at the checks. 48 % of the nodes of the bench are quiescence nodes _(79 % before the captures were skipped)_.


## Draw detection
The transposition table says what a position is worth, but not that it has already been played in the game. Without this, the engine repeats the moves in a won position and gives the draw away.

* **Before the search**, `prepare_position_history` undoes the last moves of the game, back to the last capture or pawn move _(no position from before it can come back)_, and plays them again while keeping the Zobrist key of each position in `position_keys`. The state of the game is compared to a copy at the end : if anything differs, it's put back and the draws are ignored for this search
* **During the search**, each node stores its key, and `is_position_repeated` goes back through the keys, one position out of two _(same side to play)_, and stops at the first capture or null move
* **One repetition is enough** to score 0 : if a player can repeat once, he can repeat again
* **50 moves rule** : `position_halfmove_clocks` counts the half-moves without capture or pawn move, 100 gives a draw. A position loaded from a FEN starts with the count of the FEN
* This test is made **before** the transposition table, because the value stored there doesn't know the positions already played
* `is_draw_detection_enabled` turns it off _(it was used to measure what it brings : +45 Elo)_


## Transposition table
The same position is reached by different orders of moves. The table keeps what was found the first time.

#### Zobrist key
`get_zobrist_key` gives a 64 bits number for the position, by combining with XOR one random number for :
* each piece on each square _(64 × 14 numbers)_
* the side to play
* the castling rights _(one number per value of the 6 bits of rights)_
* the file of the en passant, when the last move is a pawn moved two squares

The key is recomputed from the whole board at each node, it isn't updated move by move.

#### An entry
| Field | Content |
|---|---|
| `zobrist_key` | the full key, to check that it's the right position |
| `depth` | the number of half-moves searched under this position |
| `value` | the score |
| `cut_flag` | `EXACT` : the real score, `BETA_CUT` : the score is at least this value, `ALPHA_CUT` : the score is at most this value |
| `move` | the best move found |
| `age` | the number of the search that wrote the entry |

* The index is `key % size`, with one entry per index : two positions with the same index replace each other
* An entry is 24 bytes, the option `Hash` gives the size in MB _(64 by default, about 2.8 million entries)_

#### Reading
`lookup_for_evaluation_in_TT` gives the value only when the key is the same, the stored depth is at least the one asked, and the flag allows it : an `EXACT` value always, a `BETA_CUT` value when it's at least beta, an `ALPHA_CUT` value when it's at most alpha.

Even when the value can't be used, **the move of the entry is used** : it's given to the move ordering to be tried first.

#### Writing
* An entry is replaced when the new search is at least as deep, or when it was written by a previous search _(the age changes at each search with `start_new_search_in_TT`)_. Without the age, a deep entry of a position left 20 moves ago would stay forever
* When the new search has no best move for a position already there _(no move was better than alpha)_, the previous best move is kept
* **Mate scores** are counted from the root when they are in the search, and from the position when they are in the table : `correct_mate_score_for_storage` and `correct_retrieved_mate_score` convert them, so a mate found at one depth stays right when the position is met at another depth


## Move ordering
The alpha-beta pruning cuts much more when the best move is searched first. `score_moves` gives a score to each move, and `pick_next_move` takes the best one left each time : the whole list isn't sorted, because a cutoff often comes from the first moves.

| Order | Move | Score |
|---:|---|---:|
| 1 | the move of the transposition table | 10 000 000 |
| 2 | capture that doesn't lose material | 1 000 000 + 16 × captured piece − capturing piece |
| 3 | promotion without capture | 950 000 |
| 4 | the two killer moves | 900 000 and 890 000 |
| 5 | the other quiet moves | their history, + 4 000 for a castle, − 2 000 if the arrival square is attacked by an opponent pawn |
| 6 | capture that loses material | − 1 000 000 + what is lost |

* **Killer moves** : the last two quiet moves that made a cutoff at the same distance from the root. They are forgotten at each search
* **History** : a score for each color, starting square and arrival square, between −16 384 and 16 384. A quiet move that makes a cutoff gains points _(more when the depth left is high)_, the quiet moves tried before it lose as many. It's halved at each search
* **Exchange score** _(`get_exchange_score`)_ : what is won or lost when each side captures on the square with its least valuable piece, and stops when continuing is bad for it. The pinned pieces aren't taken into account. It's only computed when the captured piece is worth less than the one that captures
* Measured by `bench 6` : 96 % of the beta cutoffs are made by the first move tried _(81 % before the killer moves, the history and the exchange score)_


## Evaluation
`evaluate` gives the score of a position in hundredths of a pawn, seen from the side to play. It's computed as white minus black, then the sign is changed if black is playing. The weights were chosen by hand until the version 1.3, then adjusted on 4 million positions _(see [Tuning](../Tuning/))_.

#### Game phase
The **endgame transition** goes from 0 _(middle game)_ to 1 _(endgame)_. It's computed from the pieces left without the pawns : queen 45, rook 20, bishop 10, knight 10. With the pieces of the start _(125 for each side)_ it's 0, and it grows as the pieces are exchanged.
* **The piece square tables use the pieces of both sides**, so the two kings are always in the same phase. Until the version 1.3 each side had its own phase, and the king of a side that had lost its queen went to the center in front of the queen of the opponent
* **The king safety and the mop up use the pieces of the opponent only**, because they are the ones that attack or defend a king

#### The terms
| Term | What it measures |
|---|---|
| Material | pawn 76, knight 330, bishop 349, rook 545, queen 1003 _(the exchanges in the search keep the values of `Constants.h`)_ |
| Piece square tables | the bonus of each piece for the square it's on |
| Pawns | passed pawns and isolated pawns |
| King safety | pawn shield, king left in the center, open files near the king |
| Mop up | the king helps to mate in a won endgame |

* **Piece square tables** : one table per piece and per color. The pawns and the kings have a second table for the endgame, and their score is `transition × endgame table + (1 − transition) × middle game table` : the king hides in a corner in the middle game and comes to the center in the endgame, the pawns are pushed in the endgame
* **Passed pawn** : no opponent pawn in front of it or on the two files next to it. The bonus grows as it gets closer to the promotion : 19, 20, 41, 55, 89, 114
* **Isolated pawns** : no friendly pawn on the files next to it. The penalty depends on their number : 14, 27, 35, 58, ... Until the version 1.3, a pawn on the files a and h was never seen as isolated
* **Pawn shield** : when the king is on the files a, b, c or f, g, h, each pawn missing in front of it gives a penalty, smaller when the pawn is only one square further. The penalty is read in a table with their sum _(`pawn_shield_penalties`)_, where several missing pawns cost much more than one
* **King in the center** : when the king is on the files d or e, a penalty up to 21, bigger when the opponent pieces are developed
* **Open files** : when the opponent has two rooks or a rook and a queen, the file of the king costs 14 without opponent pawn and 74 more without friendly pawn either, and each file next to it costs 5 and 27 more. Until the version 1.3, the file on the left of the king wasn't looked at
* The whole king safety is multiplied by `1 − transition of the opponent`, and by 0.6 more when the opponent has no queen : a king doesn't need a shield when there is nothing left to attack it
* **Mop up** : when a side is ahead by more than two pawns and the opponent has few pieces left, a bonus for bringing its king close to the opponent king and for the opponent king being far from the center, weighted by the transition. The second part read the square of the friendly king until it was corrected after the measures of the version 1.2

`Pre_Computed_Data` holds what these terms read : the distance between two squares, the distance of a square to the center, and for each king square the squares where the pawns of its shield should be.


## Opening book
The book is `Data/Opening_Book.txt` : **5182 positions and 6617 moves**, up to 20 half-moves. Each line is a position _(the three first fields of a FEN)_ followed by its moves with their weights :
```
rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq e2e4 3935 d2d4 3236 ...
```

#### In the engine
* `load_opening_book` reads the file once at the start. Nothing is written on the disk
* `get_move_from_book` looks for the current position in the book, not for the moves played : **two orders of moves that lead to the same position give the same answers**
* **The move is drawn at random with a chance proportional to its weight** : the engine doesn't always play the same opening, but the moves played often and with good results come more often. Only the legal moves are drawn
* The book is used on the first 20 half-moves by default. When both sides follow it, the game leaves it after 15 half-moves on average _(400 games drawn)_
* `set_opening_book_usage(enabled, max_plies)` and `set_opening_book_path` change it _(options `OwnBook`, `BookPlies` and `BookFile` of the UCI program)_, and `set_fixed_seed` replays the same choices _(option `Seed`)_

#### How it's made
`Data/build_opening_book.py` makes it from `Data/Download_Games.txt`, 7749 master games with a result once the duplicates are left out :

1. **Grouping by position** the first 20 half-moves of all the games
2. **Counting** : a move needs 3 games to be kept, a move seen once or twice says nothing
3. **Weight** : 2 points for each win and 1 for each draw of the side that plays the move. The lost games count too : keeping only the wins would throw away the 55 % of draws, and a win is often decided long after the opening
4. **Checking with Stockfish** _(40 000 nodes for each position)_ : a move that loses more than 0.50 pawn, or that leaves its side more than 1 pawn behind, is removed. There were 33 of them

```bash
python3 build_opening_book.py
```
It takes about 12 minutes with one process at the lowest priority. The scores are kept, so it can be stopped and resumed. `--min-games`, `--max-plies`, `--max-loss` and `--nodes` change the settings.

The first book chose between its moves with the same chance for each : `1. c3`, played in one game out of 7756, came as often as `1. e4`. **The gain of the new one in Elo hasn't been measured.** `Data/Opening_in_Games.txt`, the 3556 openings of the first book, is kept for the openings imposed by the [Benchmark](../../Benchmark/).


## Using the search from another program
The search is driven by global variables declared in `Search.h` :

| Variable | Role |
|---|---|
| `forced_think_time_in_ms` | time of the search in ms, 0 to let `choose_think_time` decide |
| `forced_max_depth` | maximum depth, 0 for no limit |
| `forced_max_nodes` | maximum number of nodes, 0 for no limit _(used by [Tuning](../Tuning/))_ |
| `is_search_stop_requested` | set to true from another thread to stop the search |
| `search_iteration_callback` | function called each time a depth is completed, with the depth, the score and the best move |
| `search_statistics` | the counters of the last search |
| `is_draw_detection_enabled` | to turn the draw detection off |

The UCI program uses all of them : the callback writes the `info depth ... score ... pv ...` lines.


## Limitations
* The AI only promotes a pawn to a queen, in the search and in the opening book
* The draw by insufficient material isn't taken into account
* The quiescence search doesn't look at the checks
* The transposition table never gives back a value of exactly 0 _(`lookup_for_evaluation_in_TT` ignores them)_, so the drawn positions are searched again
* The Zobrist key is recomputed from the whole board at every node
* `choose_think_time` uses the clocks of the game settings and gives 5 seconds by default : the UCI program doesn't use it
* The search still prints its debug texts on the standard output _(the UCI program sends them to nowhere unless `debug on`)_
