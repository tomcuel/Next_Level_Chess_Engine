# Next Level Chess Engine
> A chess engine written in C, with the UCI protocol and an automated benchmark that measures its level. The current version, 1.4, is estimated at **2448 ± 56 Elo** against Stockfish limited in strength (8 s + 0.08 s per move).

This repository starts from the last version of [Benchmark_Chess_Engine](https://github.com/tomcuel/Benchmark_Chess_Engine), my original engine with its bugs and its speed corrected, estimated at **2198 ± 62 Elo**. Everything before it is in that repository. Here, the goal is to make it as strong as possible : first a modern search _(done)_, then a real evaluation, in the way of Stockfish _(to do)_.

| | |
|---|---|
| Estimated level | 2448 ± 56 Elo _(300 short games against Stockfish limited from 1800 to 2800)_ |
| Speed | 5 900 000 positions per second, depth 11.0 on average in 170 ms |
| Reliability | 0 loss on time, illegal move or crash in 298 games |
| Language | C for the engine _(standard library only)_, Python 3 for the benchmark _(no package)_ |

**This level is optimistic.** The benchmark games are short, and most of them are stopped as soon as one side is far ahead, so they barely test the late game, which is where the evaluation of the engine is the weakest. In a real game, played until the end, the result would probably be lower.

#### Table of contents
* [Path tree](#path-tree)
* [To run this project](#to-run-this-project)
* [What the engine does](#what-the-engine-does)
* [What changed since Benchmark_Chess_Engine](#what-changed-since-benchmark_chess_engine)
* [Results](#results)
* [What comes next](#what-comes-next)
* [Limitations](#limitations)
* [Structure of the code](#structure-of-the-code)


## Path tree
```
Next_Level_Chess_Engine/
├── Chess_Engine/
│   ├── Alpha_Beta/       # the search, the evaluation, the move ordering, the transposition table, the opening book
│   ├── Game_Treatment/   # the board, the move generation, the log of the game, the FEN positions
│   ├── Tuning/           # the programs that adjust the weights of the evaluation on millions of positions
│   ├── UCI/              # the programs : the UCI engine, the perft check, the self-play check
│   └── Useful/           # the types, the constants and the functions unrelated to chess
│
└── Benchmark/            # the tournaments against Stockfish, the Elo estimation, the SPRT tests, the reports
```

Each folder has its own README : [Game_Treatment](./Chess_Engine/Game_Treatment/), [Alpha_Beta](./Chess_Engine/Alpha_Beta/), [Tuning](./Chess_Engine/Tuning/), [UCI](./Chess_Engine/UCI/), [Useful](./Chess_Engine/Useful/), [Benchmark](./Benchmark/).


## To run this project
In the root of the project folder :

| Goal | Command |
|---|---|
| Compiling the three programs | `make -C Chess_Engine` |
| Talking to the engine | `./Chess_Engine/UCI/UCI.x` |
| Checking the move generation | `./Chess_Engine/UCI/Perft.x` |
| Measuring the search on 10 fixed positions | `./Chess_Engine/UCI/UCI.x bench 6` |
| Watching the engine play against itself | `./Chess_Engine/UCI/Engine_Check.x 1000 16 42` |
| Measuring its level _(from the `Benchmark` folder, about 25 minutes)_ | `python3 benchmark.py --config configs/calibration_high.json` |
| Comparing a change to the version 1.4 _(from the `Benchmark` folder)_ | `./run_sprt.sh <new name> v1.4` |

The benchmark needs Python 3, Stockfish and Fastchess, see [Benchmark](./Benchmark/).

#### Asking a move to the engine
```
> setoption name OwnBook value false
> position startpos moves e2e4 e7e5
> go depth 5
info depth 1 score cp 51 nodes 59 nps 59000 hashfull 0 time 0 pv b1c3
...
info depth 5 score cp 27 nodes 36755 nps 1113787 hashfull 2 time 33 pv b1c3
bestmove b1c3
```
_(the lines starting with `>` are typed, without the `>`. Without the first line, the move comes from the opening book)_

#### Playing against it
The engine has no board of its own : a chess interface shows the board, holds the clocks and asks the engine for its moves. Any interface that speaks UCI works, here with [BanksiaGUI](https://banksiagui.com/), free and available on macOS :

1. Installing it : `brew install --cask banksiagui`
2. Compiling the engine : `make -C Chess_Engine`
3. Opening BanksiaGUI. On the first launch macOS may block it because it doesn't come from the App Store : right click on the application in `/Applications`, then **Open**
4. Adding the engine, once :
    * opening the settings with **⌘ ,** _(the menu **Settings**, that macOS can move to the menu **banksiagui**)_
    * choosing the page **Engines** in the list on the left
    * clicking **Add** _(« Add a new engine »)_ : the window **Add/Edit Engine** opens
    * in **Engine file:**, choosing the file `Chess_Engine/UCI/UCI.x` of this project, or dropping it on the window
    * leaving the name, the protocol and the **Working folder:** empty : BanksiaGUI detects them by asking the engine
    * validating : the engine appears in the list **Engines (n)**, and **Configure** shows its options
5. Starting a game against it :
    * **New game** _(⌘ /)_ opens the window **Game setup**
    * **White:** and **Black:** : **Human** for the color you play, the engine for the other one
    * **Time control:** : a game with a clock, for example 5 minutes + 3 seconds per move
    * **Create a new game on the current tab**, then validating
    * **New Human Game** is a game between two humans, it doesn't use the engine

The names above are the ones of the interface of BanksiaGUI 0.58 in English. They were read from the texts of the program, not on the screen : the place of a button can differ a little.

A few things to know :
* **A time control with a clock** is the best choice : the engine shares its time over the game. With a fixed time per move, it thinks exactly this time at every move
* **Its first moves** come from its opening book _(20 half-moves at most)_ and are drawn at random, so it doesn't always play the same opening
* **The level measured (about 2350)** was at 8 s + 0.08 s per move : with more time it searches deeper, it's at least as strong
* **The option `Hash`** _(64 MB)_ can be changed in the settings, page **Engines**, button **Configure**. The other options of the engine are described in [UCI](./Chess_Engine/UCI/#options)
* The engine finds its opening book by itself, from wherever the interface launches it
* **BanksiaGUI has its own opening books** _(Cerebellum and Fruit)_, active by default on the first 20 half-moves for the engines : in a game between two engines, these moves are played at once by the interface, so the game seems to start in the middle game. They can be turned off or shortened in the settings, page of the books : the column **Active** of each book, and **max ply:** for the number of half-moves. With them turned off, this engine uses its own book again
* Other free interfaces work the same way : Cute Chess, En Croissant, Arena _(Windows)_

#### Playing against Stockfish at a chosen level
BanksiaGUI comes with Stockfish 15.1, which plays at full strength by default _(around 3500 Elo or more, far above any human and above this engine)_. Its level can be lowered, to play against it or to make it play this engine :

1. Opening the settings with **⌘ ,**, page **Engines**
2. Selecting **stockfish15.1** in the list, then **Configure**
3. Setting the options of Stockfish :

| Option | Value | Effect |
|---|---|---|
| `UCI_LimitStrength` | checked | turns the limitation on |
| `UCI_Elo` | from 1350 to 2850 | the level aimed at, in Elo |
| `Skill Level` | from 0 to 20 | another way to weaken it, coarser : it doesn't match a precise Elo. Only used when `UCI_LimitStrength` is off |

4. Validating, then starting a game with **New game** as above, with Stockfish for one color

Choosing a level :
* **For a level close to this engine** : `UCI_LimitStrength` checked and `UCI_Elo` at **2300 or 2400**, or, without the limitation, `Skill Level` at **11 or 12**. It's where the engine would score about 50 % in the benchmark _(67.0 % against 2200, 40.0 % against 2400)_
* `UCI_Elo` and `Skill Level` are the same mechanism : Stockfish turns the Elo asked into a skill level, with `Elo ≈ 1346.6 + 143.4 × level^0.806` _(formula of the source code of Stockfish 15 and 16, not measured here)_. That gives about 1350 for the level 0, 1955 for 6, 2035 for 7, 2264 for 10, 2409 for 12. The two only differ because `UCI_Elo` allows the values between two levels
* **With a slower time control**, the engine gets relatively stronger : Stockfish limited chooses its move at a depth fixed by the level, so more time barely helps it, while this engine searches deeper. At 2 minutes + 1 second, an even game is probably at a higher `UCI_Elo` than in the benchmark
* The benchmark used Stockfish 19, whose `UCI_Elo` goes from 1320 to 3190 : the scales of two versions of Stockfish aren't exactly the same, so a level of 2400 in 15.1 is close to the 2400 of the benchmark, not identical
* The `UCI_Elo` of Stockfish was calibrated against other engines at a fast time control : it isn't the rating of a human of the same level, a human at 2000 often finds it stronger or weaker depending on the kind of position
* To measure this engine against Stockfish at a precise level and time control, the benchmark does it : `elo_levels` and `time_control` in a configuration of [Benchmark](./Benchmark/#configuration-json-file), for example `"time_control": "120+1"` for 2 minutes + 1 second


## What the engine does

#### Board and moves
* **Bitboards** : a position is 14 integers of 64 bits, one bit per square, one integer per type of piece and per color plus one for all the pieces of each color
* **A move is 16 bits** : starting square, arrival square and a flag _(castle, en passant, pawn moved two squares, promotion)_
* **Legal move generation** : the attacks of the knights, the kings and the pawns are precomputed, the ones of the rooks and the bishops are read in tables with magic bitboards. The checks and the pinned pieces are computed once for the position, so only legal moves are generated
* **Log of the game** : every move with the piece it captured and the castling rights after it. It's what allows undoing a move, and the castling rights and the en passant are read from it
* **Positions** set from the starting position and a list of moves, or from a FEN

#### Search
* **Negamax with alpha-beta pruning** : the branches that can't change the result aren't searched
* **Iterative deepening** : depth 1, 2, 3, ... until the time is over. The move played is the one of the last depth completed
* **Quiescence search** : at the end of the depth, the captures are searched until the position is quiet, so an exchange isn't judged in its middle
* **Transposition table** indexed by a Zobrist key _(64 MB by default)_ : a position already searched isn't searched again, and its best move is tried first the next time
* **Move ordering** : the move of the transposition table, then the good captures, the promotions, the quiet moves that already made cutoffs _(killer moves and history)_, the losing captures. 96 % of the cutoffs are made by the first move tried
* **Extensions** of one half-move for a check and for a pawn reaching the 7th rank
* **Principal variation search and aspiration windows** : only the move expected to be the best is searched with a full window, the others only have to be proven not better
* **Null move pruning** : if the position is still good enough after letting the opponent play twice in a row, it isn't searched further. It's checked again with real moves when there is depth left, because of the zugzwangs
* **Late move reductions** : the quiet moves far in the list are first searched less deep _(more when the depth is high and the move far)_, and searched again fully only if they turn out better than expected
* **Pruning of the quiescence search** : the captures that lose material, or that can't bring enough, are skipped
* **Draw detection** : a position repeated or 50 moves without progress are seen as draws inside the search, so the engine doesn't repeat the moves in a won position
* **Mate scores with the distance** : the shortest mate is chosen

#### Evaluation
In hundredths of a pawn, seen from the side to play :
* **Weights adjusted on 4 million positions** of games played by the engine against itself, see [Tuning](./Chess_Engine/Tuning/)
* **Material** : pawn 76, knight 330, bishop 349, rook 545, queen 1003
* **Piece square tables** : a bonus for each piece depending on its square, with a second table for the endgame for the pawns and the king, blended as the pieces are exchanged
* **Pawn structure** : passed pawns _(up to 114 near the promotion)_, isolated pawns
* **King safety** : pawns in front of the castled king, penalty for a king left in the center, open files near the king, all of it weighted by what the opponent has left to attack
* **Won endgames** : the king is brought close to the opponent king to help the mate

#### Opening book
* 5182 positions taken from 7749 master games, up to 20 half-moves, with the moves checked by Stockfish
* A move is picked at random among the ones the book knows in the position, whatever the order of the moves that led to it. The moves played often and with good results have more chances

#### Time
* With the clocks of the game : `time remaining / 30 + 3/4 of the increment`, never more than half of the time remaining, minus a margin of 30 ms for the communication
* The clock is read every 1024 positions, and the search can be stopped at any moment with the `stop` command


## What changed since Benchmark_Chess_Engine
The board and the move generation are the same.

#### Version 1.3 : the search
All these changes were added and tested at once, so what each one brings isn't known :

* **Null move pruning**, checked again with real moves because of the zugzwangs
* **Killer moves and history** to order the quiet moves
* **Late move reductions** that grow with the depth and the place in the list
* **Pruning of the quiescence search** : the captures that lose material or can't bring enough are skipped
* **Principal variation search and aspiration windows**
* **Moves picked one by one** instead of sorting the whole list

| | Starting version | 1.3 |
|---|---:|---:|
| Positions searched at the depth 6 of the bench | 1 447 455 | 351 723 |
| Average depth in the SPRT games | 8.7 | 12.1 |
| Cutoffs made by the first move tried | 81 % | 96 % |

**+306 Elo [+259 ; +365]** in 208 games against the starting version _(157 wins, 41 draws, 10 losses)_. How it works is explained in [Alpha_Beta](./Chess_Engine/Alpha_Beta/).

#### Version 1.4 : the evaluation
The terms are the same, but two errors were corrected and the weights were adjusted. These changes were tested at once too :

* **One game phase for both sides**, instead of one for each side
* **The edge of the board** : the isolated pawns on the files a and h, and the open file on the left of the king, weren't seen
* **Weights adjusted automatically** _(Texel tuning)_ on 4 068 112 quiet positions, from 44 589 games of the engine against itself

**+143 Elo [+104 ; +186]** in 244 games against the version 1.3 _(142 wins, 55 draws, 47 losses)_. **It doesn't come from the endgame** : in 517 games started from balanced endgames and played to the end, the difference is −14 Elo [−34 ; +6].

#### Tried and not kept : separate weights for the endgame
Different weights in the middle game and in the endgame for all the pieces and the passed pawns, with a stronger mop up against a lone king : **+4 Elo [−14 ; +22]** in 874 games against the version 1.4, and **−16 Elo [−38 ; +5]** in 360 endgames. No gain was measured, so the engine stays at the version 1.4.


## Results

#### Version 1.4 against Stockfish limited in strength
| Metric | Result |
|---|---:|
| Estimated Elo (95 % confidence interval) | 2448 ± 56 |
| Games counted | 300 |
| Wins | 174 (58.0 %) |
| Draws | 21 (7.0 %) |
| Losses | 105 (35.0 %) |
| Technical losses of the engine | 0 |

| Opponent | Games | W | D | L | Score | Score of the version 1.3 |
|---|---:|---:|---:|---:|---:|---:|
| Stockfish 1800 | 50 | 46 | 2 | 2 | 94.0 % | 83.7 % |
| Stockfish 2000 | 50 | 40 | 2 | 8 | 82.0 % | 79.0 % |
| Stockfish 2200 | 50 | 36 | 4 | 10 | 76.0 % | 67.0 % |
| Stockfish 2400 | 50 | 32 | 3 | 15 | 67.0 % | 40.0 % |
| Stockfish 2600 | 50 | 17 | 3 | 30 | 37.0 % | 39.0 % |
| Stockfish 2800 | 50 | 3 | 7 | 40 | 13.0 % | 15.3 % |

The engine is ahead up to 2400, and behind from 2600.

**This number probably favors the engine** : of the 300 games played, 261 were stopped by the resign adjudication _(both engines agree on an advantage of 7 pawns or more during 4 moves)_. A clear advantage is counted as a win without being played until the end, and the endgame is the phase where the evaluation is the weakest.

#### Evolution of the versions
| Version | Content | Estimated Elo | Games | Positions per second | Nodes of the bench |
|---|---|---:|---:|---:|---:|
| Starting version | the last version of Benchmark_Chess_Engine | 2198 ± 62 | 300 | 5 302 843 | 1 447 455 |
| 1.3 | + the new search | 2351 ± 63 | 298 | 5 902 487 | 351 723 |
| 1.4 | + the tuned evaluation | 2448 ± 56 | 300 | 5 812 170 | 433 381 |

* The new search brings +153 Elo against Stockfish, with a combined margin of ±88, and +306 when the two versions play each other : the differences between two versions of the same engine are bigger than against another opponent. The levels of Stockfish weren't the same _(1600 to 2600, then 1800 to 2800)_
* The tuned evaluation brings +97 Elo against Stockfish, with a combined margin of ±84 and the same levels, and +143 against the version 1.3
* This Elo depends on the time control, on the machine and on the calibration of Stockfish limited in strength : it isn't an official rating


## What comes next
Each step is kept only if a SPRT validates it :

1. **The missing terms** : endgame knowledge, passed pawns, mobility, bishop pair, rooks on open files, doubled and backward pawns _(details in the [plan](Benchmark/PLAN.md))_
2. **A small neural network (NNUE)** in place of the handwritten evaluation, like Stockfish does
3. **Time management and several threads**


## Limitations
* The evaluation is simple, mostly in the endgame
* The AI only looks at the promotions to a queen during its search
* The draw by insufficient material isn't taken into account
* The quiescence search doesn't look at the checks
* The time given to a move doesn't depend on the position
* One thread only
* The transposition table never gives back a score of exactly 0 or −1 : these positions are searched again
* ±56 Elo with 300 games, on one machine, one time control and one family of opponents


## Structure of the code
* **One module is a `.h` and a `.c` with the same name.** The `.h` starts with a summary of the module and the list of its functions, then each function has its description and its parameters. The `.c` only has the code, commented step by step
* **The names say what the thing is**, in full words : `generate_all_possible_moves_that_capture`, `is_search_stop_requested`, `position_halfmove_clocks`
* **The comments explain why**, in particular where a bug was corrected : the reason is written next to the line, so the same mistake isn't made again

```c
/////////////////////////////////////////////////////////////////////////////////////
// Description of what the function is doing
/**
 * @param parameter_1 : description of parameter_1
 * @param parameter_2 : description of parameter_2
 * @return what the function gives back
**/
/////////////////////////////////////////////////////////////////////////////////////
header of the function
```
