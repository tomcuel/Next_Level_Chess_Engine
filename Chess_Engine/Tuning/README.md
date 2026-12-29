# Tuning of the evaluation
Two programs that adjust the weights of the evaluation _(values of the pieces, piece-square tables, pawns, king safety, mop up)_ on the results of many games, instead of choosing them by hand. They aren't part of the engine.

* [How it works](#how-it-works)
* [Using it](#using-it)
* [The positions](#the-positions)
* [The tuner](#the-tuner)
* [Result of the version 1.4](#result-of-the-version-14)
* [After a change of the evaluation](#after-a-change-of-the-evaluation)


## How it works
A good evaluation says who is going to win. So the engine plays many fast games against itself, and the weights are adjusted until the evaluation of each position predicts as well as possible the result of its game. This method is known as Texel tuning.

The tuner only makes the prediction better. **Only a match says if the engine plays better** _(`Benchmark/run_sprt.sh`)_.


## Using it
```bash
./generate_positions.sh 60 4
```
60 minutes on 4 cores. The positions go in `Data/` _(ignored by git)_. `Ctrl + C` stops everything, and the finished games are kept.
```bash
make
```
```bash
./Tuner.x 3000 0 Data/new Data/positions_*.txt
```
The new weights are written in `Data/new_tables.c`, which replaces `Alpha_Beta/Pieces_Squares_Tables.c`, and in `Data/new_weights.c`, whose lines replace the ones at the top of `Alpha_Beta/Evaluation.c`.


## The positions
* **Each game starts differently** : 8 half-moves from the opening book, then 4 random ones. A game already unbalanced by more than 3 pawns is thrown away
* **The games are played to the end** _(mate or draw by rule)_, so the endgames are in the positions too
* **The searches are limited by the nodes** : no new depth is started after 5000 nodes, and a depth is stopped at 40 000. The same seed gives the same games on any computer
* **Only the quiet positions are kept** : no check, and the best move isn't a capture or a promotion. The evaluation is only used on this kind of positions, the quiescence search deals with the others

One line for each position : the pieces, the side to play, the result _(1, 0.5 or 0)_, the score of the search and the number of the game, the last two numbers seen from white.


## The tuner
* **The evaluation is a sum** : each weight is multiplied by a number that only depends on the position, for example the number of white knights minus the number of black ones. These numbers are computed once for each position
* **It's checked against the engine** : for each position, the sum has to give back `evaluate()`. Only the rounding can differ, otherwise the tuner stops
* **From a score to a result** : `1 / (1 + exp(-scale × score))`. The scale is found once with the current weights, then it doesn't move, so a pawn stays worth about the same for the margins of the search
* **Newton's method** finds the best weights in 6 steps, by using the slope of the error for each pair of weights
* **The prior** _(first argument)_ holds each weight near its current value, as strongly as this number of positions. So a square almost never visited keeps its value instead of following the luck of a few games
* **The score part** _(second argument)_ mixes the score of the search in the target
* **One game out of 10 is kept aside**, and only used to check the weights on games they have never seen

Not tuned : the mop up _(it helps to make progress in a game already won, and the result of the game says nothing about it)_, the weights of the phase, `king_pawn_shield_scores`, the reduction without the opponent queen, and the values of the pieces used for the exchanges in the search _(`Constants.h`)_.


## Result of the version 1.4
44 589 games gave 4 068 112 positions in one hour, and the tuning took 15 seconds, with a prior of 3000 and only the results of the games.

| Error on the games | Used for the tuning | Kept aside |
|---|---:|---:|
| Weights chosen by hand | 0.09836 | 0.09723 |
| New weights | 0.09494 | 0.09414 |

Another prior _(30 to 30 000)_ or 30 % of score in the target changed the error on the games kept aside by less than 0.0005. In matches : +143 Elo against the version 1.3, but no gain in the endgames _(see [Benchmark](../../Benchmark/#results))_.


## After a change of the evaluation
`compute_coefficients` must follow `evaluate`, and a new weight has to be added to the list at the top of `Tuner.c`, to `read_weights_of_engine` and to `write_weights`. If one of them is forgotten, the check against the engine fails.
