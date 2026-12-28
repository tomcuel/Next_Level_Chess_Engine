#ifndef __MOVE_ORDERING_H__
#define __MOVE_ORDERING_H__


#include "../Game_Treatment/Board.h"
#include "../Game_Treatment/Log.h"
#include "../Game_Treatment/Moves_Treatment.h"
#include "../Game_Treatment/Settings.h"
#include "../Useful/Constants.h"
#include "../Useful/Utility.h"


/////////////////////////////////////////////////////////////////////////////////////
// Move_Ordering summary
// This part of the code is responsible for ordering the moves to improve the alpha-beta pruning, by ordering the moves that are most likely to be the best moves first.
/**
 * A summary of the supported function is given below:
 * 
 * prepare_quiet_moves_ordering : Function to call at the start of a search, it forgets the killer moves and halves the history
 * reset_quiet_moves_ordering : Function to forget everything about the quiet moves (for a new game)
 * is_quiet_move : Function to know if a move is neither a capture nor a promotion
 * is_killer_move : Function to know if a move made a cutoff at the same depth of the search
 * get_history_score : Function to get the history score of a move
 * update_quiet_moves_ordering : Function to remember a quiet move that made a cutoff
 * get_exchange_score : Function to get what is won or lost when all the captures are made on the arrival square of a move
 * score_moves : Function to give a score to the moves, the most promising ones have the highest score
 * is_losing_capture_score : Function to know if a score is the one of a capture that loses material
 * pick_next_move : Function to put the best of the moves left at a given place
 * is_square_attacked_by_opponent_pawn : Function to check if a square is attacked by an opponent pawn
**/
/////////////////////////////////////////////////////////////////////////////////////


// the highest number of half-moves between the root and a position of the main search (the maximum depth plus the extensions)
#define MAX_PLY_FROM_ROOT 128
// the history scores stay between -MAX_HISTORY_SCORE and MAX_HISTORY_SCORE
#define MAX_HISTORY_SCORE 16384


/////////////////////////////////////////////////////////////////////////////////////
// Function to call at the start of a search : it forgets the killer moves and halves the history
/////////////////////////////////////////////////////////////////////////////////////
void prepare_quiet_moves_ordering();


/////////////////////////////////////////////////////////////////////////////////////
// Function to forget everything about the quiet moves (for a new game)
/////////////////////////////////////////////////////////////////////////////////////
void reset_quiet_moves_ordering();


/////////////////////////////////////////////////////////////////////////////////////
// Function to know if a move is neither a capture nor a promotion (the move must not have been made yet)
/**
 * @param move_value : the move
**/
/////////////////////////////////////////////////////////////////////////////////////
bool is_quiet_move(move move_value);


/////////////////////////////////////////////////////////////////////////////////////
// Function to know if a move made a cutoff at the same depth of the search
/**
 * @param move_value : the move
 * @param ply_from_root : the number of half-moves from the root
**/
/////////////////////////////////////////////////////////////////////////////////////
bool is_killer_move(move move_value, int ply_from_root);


/////////////////////////////////////////////////////////////////////////////////////
// Function to get the history score of a move for the player that is playing : high if it often made cutoffs, negative if it was often tried for nothing
/**
 * @param move_value : the move (not made yet)
**/
/////////////////////////////////////////////////////////////////////////////////////
int get_history_score(move move_value);


/////////////////////////////////////////////////////////////////////////////////////
// Function to remember a quiet move that made a cutoff, to try it sooner in the other positions
/**
 * @param cutoff_move : the move that made the cutoff
 * @param quiet_moves_tried : the quiet moves tried before it
 * @param nb_quiet_moves_tried : their number
 * @param ply_remaining : the depth that was left to search
 * @param ply_from_root : the number of half-moves from the root
**/
/////////////////////////////////////////////////////////////////////////////////////
void update_quiet_moves_ordering(move cutoff_move, const move* quiet_moves_tried, int nb_quiet_moves_tried, int ply_remaining, int ply_from_root);


/////////////////////////////////////////////////////////////////////////////////////
// Function to get what is won or lost when all the captures are made on the arrival square of a move (static exchange evaluation)
// each side always captures with its least valuable piece, and stops when continuing is bad for it. The pinned pieces are not taken into account
/**
 * @param move_value : the move that starts the exchange (not made yet)
 * @return the material won by the player that makes the move, negative if it loses material
**/
/////////////////////////////////////////////////////////////////////////////////////
int get_exchange_score(move move_value);


/////////////////////////////////////////////////////////////////////////////////////
// Function to give a score to the moves : the move of the transposition tables, the good captures, the promotions, the killer moves, the quiet moves by their history, the losing captures
/**
 * @param valid_moves : the moves
 * @param nb_moves : the number of moves
 * @param scores : the array to fill with the scores
 * @param hash_move : the best move already found for this position (from the transposition tables), tried first, 0 if there is none
 * @param ply_from_root : the number of half-moves from the root (for the killer moves)
**/
/////////////////////////////////////////////////////////////////////////////////////
void score_moves(const move* valid_moves, int nb_moves, int* scores, move hash_move, int ply_from_root);


/////////////////////////////////////////////////////////////////////////////////////
// Function to know if a score given by score_moves is the one of a capture that loses material (all the moves after it are too)
/**
 * @param score : the score
**/
/////////////////////////////////////////////////////////////////////////////////////
bool is_losing_capture_score(int score);


/////////////////////////////////////////////////////////////////////////////////////
// Function to put the best of the moves left at a given place
// the moves are picked one by one instead of being all sorted, because a cutoff often happens after the first ones
/**
 * @param valid_moves : the moves
 * @param scores : their scores
 * @param index : the place to fill, the moves before it have already been tried
 * @param nb_moves : the number of moves
**/
/////////////////////////////////////////////////////////////////////////////////////
void pick_next_move(move* valid_moves, int* scores, int index, int nb_moves);


/////////////////////////////////////////////////////////////////////////////////////
// Function to check if a square is attacked by an opponent pawn
/**
 * @param square : the square to check
**/
/////////////////////////////////////////////////////////////////////////////////////
bool is_square_attacked_by_opponent_pawn(int square);


#endif /* __MOVE_ORDERING_H__ */