#include "Move_Ordering.h"


// the groups of moves are far from each other, so the order inside a group never mixes two of them
static const int hash_move_score = 10000000;
static const int good_capture_score = 1000000;
static const int promotion_score = 950000;
static const int killer_move_scores[2] = {900000, 890000};
static const int losing_capture_score = -1000000;
static const int castling_bonus = 4000;
static const int attacked_by_pawn_penalty = 2000;


// the quiet moves that made a cutoff : the last two ones at each depth of the search, and a score for each from and to squares
static move killer_moves[MAX_PLY_FROM_ROOT][2];
static int history_scores[2][NUMBER_SQUARES][NUMBER_SQUARES]; // [color][from][to]


void prepare_quiet_moves_ordering(){

    // the killer moves only make sense for the search where they were found
    memset(killer_moves, 0, sizeof(killer_moves));
    // the history is still useful for the next move of the game, but it counts less than what the new search will find
    for (int color = 0; color < 2; color++){
        for (int from = 0; from < NUMBER_SQUARES; from++){
            for (int to = 0; to < NUMBER_SQUARES; to++){
                history_scores[color][from][to] /= 2;
            }
        }
    }

}


void reset_quiet_moves_ordering(){

    memset(killer_moves, 0, sizeof(killer_moves));
    memset(history_scores, 0, sizeof(history_scores));

}


bool is_quiet_move(move move_value){

    int flag = get_flag(move_value);
    return get_type_of_piece(get_to_square(move_value)) == NOTHING && flag != En_Passant_Flag && !is_promotion_flag(flag);

}


bool is_killer_move(move move_value, int ply_from_root){

    return ply_from_root < MAX_PLY_FROM_ROOT && (killer_moves[ply_from_root][0] == move_value || killer_moves[ply_from_root][1] == move_value);

}


int get_history_score(move move_value){

    return history_scores[game_settings->color_of_player_that_is_playing][get_from_square(move_value)][get_to_square(move_value)];

}


// Function to change the history score of a move, the closer it is to its limit the less it moves, so it always stays between -MAX_HISTORY_SCORE and MAX_HISTORY_SCORE
static void add_to_history_score(move move_value, int bonus){

    int* score = &history_scores[game_settings->color_of_player_that_is_playing][get_from_square(move_value)][get_to_square(move_value)];
    *score += bonus - *score * abs(bonus) / MAX_HISTORY_SCORE;

}


void update_quiet_moves_ordering(move cutoff_move, const move* quiet_moves_tried, int nb_quiet_moves_tried, int ply_remaining, int ply_from_root){

    // the new killer move takes the first place
    if (ply_from_root < MAX_PLY_FROM_ROOT && killer_moves[ply_from_root][0] != cutoff_move){
        killer_moves[ply_from_root][1] = killer_moves[ply_from_root][0];
        killer_moves[ply_from_root][0] = cutoff_move;
    }
    // a cutoff far from the end of the search saves more positions, so it counts more
    int bonus = min(16 * ply_remaining * ply_remaining, MAX_HISTORY_SCORE / 8);
    add_to_history_score(cutoff_move, bonus);
    // the quiet moves tried before it were tried for nothing
    for (int i = 0; i < nb_quiet_moves_tried; i++){
        add_to_history_score(quiet_moves_tried[i], -bonus);
    }

}


int get_exchange_score(move move_value){

    int from = get_from_square(move_value);
    int to = get_to_square(move_value);
    int flag = get_flag(move_value);
    int color = game_settings->color_of_player_that_is_playing;

    bit_board pieces_left = (bitboards[WHITE_PIECES] | bitboards[BLACK_PIECES]) & ~(1ULL << from);
    int gains[32]; // what each capture brings to the side that makes it, if the exchange stops there
    int nb_captures = 0;
    int piece_on_square_value = get_value_of_piece(get_type_of_piece(from));

    // the first capture is the move itself
    if (flag == En_Passant_Flag){
        gains[0] = PAWN_VALUE;
        pieces_left &= ~(1ULL << ((color == WHITE) ? to-8 : to+8));
    }
    else {
        gains[0] = get_value_of_piece(get_type_of_piece(to));
    }
    if (is_promotion_flag(flag)){
        piece_on_square_value = get_value_of_piece(get_type_of_promoted_piece(flag, color));
        gains[0] += piece_on_square_value - PAWN_VALUE;
    }

    // then each side captures again on the square with its least valuable piece
    int side = 1-color;
    while (nb_captures < 31){
        // the pieces that were behind the ones already used are found because the pieces left are given
        bit_board attackers = get_attackers_of_square(1-side, to, pieces_left) & pieces_left;
        if (attackers == 0){
            break;
        }
        int first_type = (side == WHITE) ? PAWN_WHITE : PAWN_BLACK;
        int type = first_type;
        while ((attackers & bitboards[type]) == 0){
            type++;
        }
        // the king can't capture a piece that is still defended
        if (type == first_type + KING_WHITE && (get_attackers_of_square(side, to, pieces_left) & pieces_left)){
            break;
        }
        nb_captures++;
        gains[nb_captures] = piece_on_square_value - gains[nb_captures-1];
        piece_on_square_value = get_value_of_piece(type);
        bit_board pieces_of_type = attackers & bitboards[type];
        pieces_left &= ~(pieces_of_type & (~pieces_of_type + 1));
        side = 1-side;
    }

    // going back from the end : a side stops the exchange when continuing isn't good for it
    while (nb_captures > 0){
        gains[nb_captures-1] = min(gains[nb_captures-1], -gains[nb_captures]);
        nb_captures--;
    }
    return gains[0];

}


void score_moves(const move* valid_moves, int nb_moves, int* scores, move hash_move, int ply_from_root){

    for (int i = 0; i < nb_moves; i++){

        // the best move found for this position in a previous search (kept in the transposition tables) is tried first
        // it's very often still the best one, so the alpha-beta pruning can cut the other moves much sooner
        if (!is_move_null(hash_move) && valid_moves[i] == hash_move){
            scores[i] = hash_move_score;
            continue;
        }

        int flag = get_flag(valid_moves[i]);
        int captured_piece = (flag == En_Passant_Flag) ? PAWN_WHITE : get_type_of_piece(get_to_square(valid_moves[i]));

        // the captures : the most valuable piece captured first, by the least valuable piece
        if (captured_piece != NOTHING){
            int captured_value = get_value_of_piece(captured_piece);
            int capturing_value = get_value_of_piece(get_type_of_piece(get_from_square(valid_moves[i])));
            // when the captured piece is worth less than the one that captures it, it depends on the pieces that defend it
            int exchange_score = (captured_value >= capturing_value) ? 0 : get_exchange_score(valid_moves[i]);
            if (exchange_score >= 0){
                scores[i] = good_capture_score + 16 * captured_value - capturing_value;
            }
            else {
                scores[i] = losing_capture_score + exchange_score;
            }
        }
        else if (is_promotion_flag(flag)){
            scores[i] = promotion_score;
        }
        // the quiet moves : the ones that already made cutoffs first
        else if (ply_from_root < MAX_PLY_FROM_ROOT && valid_moves[i] == killer_moves[ply_from_root][0]){
            scores[i] = killer_move_scores[0];
        }
        else if (ply_from_root < MAX_PLY_FROM_ROOT && valid_moves[i] == killer_moves[ply_from_root][1]){
            scores[i] = killer_move_scores[1];
        }
        else {
            scores[i] = get_history_score(valid_moves[i]);
            if (flag == Castle_Flag){
                scores[i] += castling_bonus;
            }
            if (is_square_attacked_by_opponent_pawn(get_to_square(valid_moves[i]))){
                scores[i] -= attacked_by_pawn_penalty;
            }
        }

    }

}


bool is_losing_capture_score(int score){

    return score <= losing_capture_score;

}


void pick_next_move(move* valid_moves, int* scores, int index, int nb_moves){

    int best_index = index;
    for (int i = index+1; i < nb_moves; i++){
        if (scores[i] > scores[best_index]){
            best_index = i;
        }
    }
    int temp_score = scores[index];
    scores[index] = scores[best_index];
    scores[best_index] = temp_score;
    move temp_move = valid_moves[index];
    valid_moves[index] = valid_moves[best_index];
    valid_moves[best_index] = temp_move;

}


bool is_square_attacked_by_opponent_pawn(int square){

    int file_square = get_file(square);

    // if the player is white, we check if the square is attacked by a black pawn
    if (game_settings->color_of_player_that_is_playing == WHITE){
        // the black pawn could be on the left and one square up (square + 7), but we need to check if the square is not on the left border of the board
        if (square + 7 < NUMBER_SQUARES && file_square != 0 && (bitboards[PAWN_BLACK] & (1ULL << (square + 7)))){
            return true;
        }
        // the black pawn could be on the right and one square up (square + 9), but we need to check if the square is not on the right border of the board
        if (square + 9 < NUMBER_SQUARES && file_square != 7 && (bitboards[PAWN_BLACK] & (1ULL << (square + 9)))){
            return true;
        }
    }
    // if the player is black, we check if the square is attacked by a white pawn
    else if (game_settings->color_of_player_that_is_playing == BLACK){
        // the white pawn could be on the left and one square down (square - 9), but we need to check if the square is not on the left border of the board
        if (square - 9 >= 0 && file_square != 0 && (bitboards[PAWN_WHITE] & (1ULL << (square - 9)))){
            return true;
        }
        // the white pawn could be on the right and one square down (square - 7), but we need to check if the square is not on the right border of the board
        if (square - 7 >= 0 && file_square != 7 && (bitboards[PAWN_WHITE] & (1ULL << (square - 7)))){
            return true;
        }
    }

    // default return value
    return false;

}
