#include "Evaluation.h"


// the weights of the evaluation, with the piece square tables : they are adjusted by the tuner (../Tuning)
// (the values of the pieces in Constants.h are for the exchanges in the search, they aren't used here)
const int piece_evaluation_values[5] = {76, 330, 349, 545, 1003}; // pawn, knight, bishop, rook, queen
const int passed_pawn_bonuses[7] = {0, 114, 89, 55, 41, 20, 19}; // by number of squares left before the promotion
const int isolated_pawn_penalty_by_count[9] = {0, -14, -27, -35, -58, -52, -83, -81, -75};
const int pawn_shield_penalties[16] = {0, 1, 4, -5, 11, 25, 8, 22, 47, 37, 52, 72, 143, 141, 131, 101}; // by sum of the king_pawn_shield_scores of the missing pawns
const int uncastled_king_penalty_max = 21;
const int open_file_penalties[2][2] = {{5, 27}, {14, 74}}; // [is it the file of the king][without any pawn of the opponent, added when there is none of ours either]
const int mop_up_weights[2] = {4, 10}; // our king close to the opponent king, the opponent king far from the center


// how much each pawn missing in front of the king counts (one rank in front of the king, then only moved one rank further), it isn't tuned
const int king_pawn_shield_scores[6] = {4, 7, 4, 3, 6, 3};


// what each piece counts in the phase of the game : the more pieces are left, the further the endgame is
#define QUEEN_ENDGAME_WEIGHT 45
#define ROOK_ENDGAME_WEIGHT 20
#define BISHOP_ENDGAME_WEIGHT 10
#define KNIGHT_ENDGAME_WEIGHT 10
// the weight of all the pieces of one side at the start of the game
#define ONE_SIDE_START_WEIGHT (QUEEN_ENDGAME_WEIGHT + 2 * ROOK_ENDGAME_WEIGHT + 2 * BISHOP_ENDGAME_WEIGHT + 2 * KNIGHT_ENDGAME_WEIGHT)
#define BOTH_SIDES_START_WEIGHT (2 * ONE_SIDE_START_WEIGHT)


// Function to get the piece square score of the pawns or of the king of a color
// the score goes progressively from the middle game table to the endgame table
// (the two tables are added up separately and divided only once, so nothing is lost by rounding each piece)
static int get_blended_piece_square_score(bit_board pieces, int endgame_transition, const int middle_game_table[BOARD_SIZE][BOARD_SIZE], const int endgame_table[BOARD_SIZE][BOARD_SIZE]){

    int middle_game_score = 0;
    int endgame_score = 0;
    while (pieces){
        int i = __builtin_ctzll(pieces);
        pieces &= pieces - 1;
        middle_game_score += middle_game_table[7-get_rank(i)][get_file(i)];
        endgame_score += endgame_table[7-get_rank(i)][get_file(i)];
    }
    return (endgame_transition * endgame_score + (BOTH_SIDES_START_WEIGHT - endgame_transition) * middle_game_score) / BOTH_SIDES_START_WEIGHT;

}


void piece_square_tables_evaluation(int endgame_transition, int* white_piece_square_tables_score, int* black_piece_square_tables_score){

    // the score of the knights, bishops, rooks and queens is kept up to date at each move, only the pawns and the kings are left
    *white_piece_square_tables_score = piece_square_scores[WHITE]
        + get_blended_piece_square_score(bitboards[PAWN_WHITE], endgame_transition, whitePawn_PST, whitePawn_PST_end)
        + get_blended_piece_square_score(bitboards[KING_WHITE], endgame_transition, whiteKing_PST, whiteKing_PST_end);
    *black_piece_square_tables_score = piece_square_scores[BLACK]
        + get_blended_piece_square_score(bitboards[PAWN_BLACK], endgame_transition, blackPawn_PST, blackPawn_PST_end)
        + get_blended_piece_square_score(bitboards[KING_BLACK], endgame_transition, blackKing_PST, blackKing_PST_end);

}


bit_board get_adjacent_file_mask(int file_index){

    // the files a and h only have one adjacent file, the other mask is empty
    // (it must not be the file itself, otherwise a pawn on the edge would always see itself as a neighbor and never be isolated)
    bit_board file_left_mask = (file_index > 0) ? File_A_mask << (file_index - 1) : 0;
    bit_board file_right_mask = (file_index < 7) ? File_A_mask << (file_index + 1) : 0;

    // returning the mask of the pawn by combining the file mask and the two shifted file masks
    return file_left_mask | file_right_mask;

}


bit_board get_pawn_mask(int pawn_position, bit_board pawn_bitboard, int color){

    // getting the file index of the pawn position
    int file_index = get_file(pawn_position);
    // getting the mask of the pawn
    // getting the file mask 
    bit_board file_mask = File_A_mask << file_index;
    bit_board adjacent_mask = get_adjacent_file_mask(file_index);
    // getting the mask of the pawn by combining the file mask and the two shifted file masks
    bit_board pawn_mask = file_mask | adjacent_mask;

    // getting the rank index of the pawn position
    int rank_index = get_rank(pawn_position);
    // getting the rank mask, looking forward (forward means different things for white and black)
    int forward_rank_index = (color == WHITE) ? (rank_index + 1) : (7-(rank_index - 1));
    bit_board rank_mask = 0;
    // there is no rank in front of the pawn (it's on the last rank), so the mask is empty
    // (shifting a 64 bits integer by 64 isn't defined in C, it has to be dealt with separately)
    if (forward_rank_index > 7) {
        return 0;
    }
    if (color == WHITE) {
        // getting the rank mask, looking forward
        rank_mask = Full_Bitboard_mask << (forward_rank_index * 8);
    } 
    else {
        // getting the rank mask, looking forward, the other way around on the board
        rank_mask = Full_Bitboard_mask >> (forward_rank_index * 8);
    }

    // returning the mask of the pawn (combining the file and rank masks)
    return pawn_mask & rank_mask;

}


int evaluate_pawns(int color, bit_board friendly_pawn_bitboard, bit_board opponent_pawn_bitboard){

    int bonus = 0;
    int number_of_isolated_pawns = 0;

    // we look for each pawn to determine its positional score
    bit_board pawns_left = friendly_pawn_bitboard;
    while (pawns_left){
        int pawn_position = __builtin_ctzll(pawns_left);
        pawns_left &= pawns_left - 1;

        // getting a bitboard composed of 1 at the possible reachable squares for the pawn (the mask)
        // it's the squares up and the one that left and right of the pawn (if it is not on the edge of the board)
        bit_board pawn_mask = get_pawn_mask(pawn_position, friendly_pawn_bitboard, color);
        // if the pawn is a passed pawn (no opponent pawn in front of it or ready to eat it on the left or right)
        if ((opponent_pawn_bitboard & pawn_mask) == 0){

            // getting the rank of the pawn and the number of squares to promote
            int rank = get_rank(pawn_position);
            int nb_squares_to_promote = (color == WHITE) ? 7 - rank : rank;
            // adding the bonus of the passed pawn to the total bonus
            bonus += passed_pawn_bonuses[nb_squares_to_promote];

        }
        // if the pawn is isolated (no friendly pawn on the left or right)
        if ((friendly_pawn_bitboard & get_adjacent_file_mask(get_file(pawn_position))) == 0){
            number_of_isolated_pawns++;
        }

    }

    // returning the bonuses minus the penalty points
    return bonus + isolated_pawn_penalty_by_count[number_of_isolated_pawns];

}


int mop_up_score(int color, int friendly_material, int opponent_material, int opponent_endgame_transition){

    // if the friendly side is ahead in the endgame, bring its king closer to the opponent king and push the opponent king to the edge
    if (friendly_material > opponent_material + 2 * piece_evaluation_values[0] && 10 * opponent_endgame_transition > 3 * ONE_SIDE_START_WEIGHT){
        
        int mop_up_score = 0;
        // getting the colors of the kings 
        int friendly_color = (color == WHITE) ? WHITE : BLACK;
        int opponent_color = (color == WHITE) ? BLACK : WHITE;
        // getting the indexes of the differents kings 
        int friendly_king_index = get_king_index(bitboards, friendly_color);
        int opponent_king_index = get_king_index(bitboards, opponent_color);
        // encouraging the friendly king to go closer to the opponent king
        mop_up_score += mop_up_weights[0] * (14 - Orthogonal_Distance[friendly_king_index][opponent_king_index]);
        // encouraging the friendly king to push the opponent king to the edge of the board
        mop_up_score += mop_up_weights[1] * Centre_Manhattan_Distance[opponent_king_index];
        // returning the mop up score multiplied by the endgame transition
        return mop_up_score * opponent_endgame_transition / ONE_SIDE_START_WEIGHT;

    }

    // default if we're not in a situation of endgame to push the king closer to the opponent king
    return 0;
    
}


int king_pawn_shield_score(int color, int opponent_material, int opponent_endgame_transition, int nb_opponent_queens, int nb_opponent_rooks, int opponent_PST_score){

    // there is no need of a king pawn shield if we're in the endgame since we're pushing our king towards the other king
    if (opponent_endgame_transition >= ONE_SIDE_START_WEIGHT){
        return 0;
    }

    // setting some penalties
    int penalty = 0;
    int uncastled_king_penalty = 0;

    // getting where the king is
    int king_square = get_king_index(bitboards, color);
    int king_file = get_file(king_square);

    // we look if there is a good pawn shield for the king, when it's in a safe spot on a side file (files a, b, c or f, g, h : where it goes when it castles)
    if (king_file <= 2 || king_file >= 5){

        int pawn_shield_squares[6];

        // udpating the pawn shield squares with the precomputed values
        for (int i=0; i<6; i++){
            pawn_shield_squares[i] = (color == WHITE) ? Pawn_Shield_Squares_White[king_square][i] : Pawn_Shield_Squares_Black[king_square][i];
        }
        // getting the number of pawn shield squares
        int nb_pawn_shield_squares = 0;
        for (int i=0; i<6; i++){
            if (pawn_shield_squares[i] != -1){
                nb_pawn_shield_squares++;
            }
        }

        // going through the pawn shield squares
        for (int i = 0; i<divide_by_two(nb_pawn_shield_squares); i++){

            // if the square is not a pawn shield square, we add a penalty
            if ((!(bitboards[PAWN_WHITE] & (1ULL << pawn_shield_squares[i])) && color == WHITE) || (!(bitboards[PAWN_BLACK] & (1ULL << pawn_shield_squares[i])) && color == BLACK)){
                
                // we add a little penalty if the square is not a pawn shield square but the one above is (rank +- 1 is not but rank +-2 is)
                if (nb_pawn_shield_squares > 3 && ((bitboards[PAWN_WHITE] & (1ULL << pawn_shield_squares[i+3]) && color == WHITE) || (bitboards[PAWN_BLACK] & (1ULL << pawn_shield_squares[i+3]) && color == BLACK))){
                    penalty += king_pawn_shield_scores[i+3];
                }  
                // we add a penalty if the square is not a pawn shield square (a bit stronger than the one before)
                else {
                    penalty += king_pawn_shield_scores[i];
                }

            }

        }

        // the penalty grows faster than the number of missing pawns
        penalty = pawn_shield_penalties[penalty];

    }
    // we then look if the king is castled, if not, we add a penalty depending on the developpement of the others player pieces (PST)
    else {

        uncastled_king_penalty = uncastled_king_penalty_max * int_clamp(opponent_PST_score + 10, 0, 130) / 130;

    }

    // dealing with open file against the king
    int open_file_penalty = 0;

    // if there is enough threating pieces on the opposite side, we look if some penalties needs to be applied
    if (nb_opponent_rooks > 1 || (nb_opponent_rooks > 0 && nb_opponent_queens > 0)){

        // getting the friendly and opponent pawns bitboards
        bit_board friendly_pawn_bitboard = (color == WHITE) ? bitboards[PAWN_WHITE] : bitboards[PAWN_BLACK];
        bit_board opponent_pawn_bitboard = (color == WHITE) ? bitboards[PAWN_BLACK] : bitboards[PAWN_WHITE];

        // looking if the file of the king and the ones next to it are open (there is only one next to it on the edge of the board)
        for (int attack_file = max(0, king_file-1); attack_file <= min(7, king_file+1); attack_file++){

            // getting the file mask 
            bit_board file_A = 0x101010101010101; // A file full of bits 
            bit_board file_mask = file_A << attack_file;
            bool is_king_file = (attack_file == king_file); // if the file is the king file, return true, otherwise false

            // if there is no opponent pawn on the file, then it's an open file for a potential rook or queen, we need to apply a penalty for that (since it's mainly because of us that an ennemy file can be empty)
            if ((opponent_pawn_bitboard & file_mask) == 0){
                
                open_file_penalty += open_file_penalties[is_king_file][0];
                // then, if the file is free, we need to look if there is a pawn of our own on the file to defend the king from a potential rook or queen
                if ((friendly_pawn_bitboard & file_mask) == 0){
                    open_file_penalty += open_file_penalties[is_king_file][1];
                }

            }

        }

    }

    // the penalties matter less when the opponent has fewer pieces left to attack the king
    int penalties = penalty + uncastled_king_penalty + open_file_penalty;
    int weighted_penalties = penalties * (ONE_SIDE_START_WEIGHT - opponent_endgame_transition);
    // if there is no opponent queen, we even can lower the penalty (to 60 %)
    if (nb_opponent_queens == 0){
        return -(weighted_penalties * 3) / (ONE_SIDE_START_WEIGHT * 5);
    }

    // returning the penalties
    return -weighted_penalties / ONE_SIDE_START_WEIGHT;

}


int evaluate(){

    // getting all the necessary info concerning the white material
    // getting the numbers of pieces
    int nb_white_pawns = __builtin_popcountll(bitboards[PAWN_WHITE]);
    int nb_white_knights = __builtin_popcountll(bitboards[KNIGHT_WHITE]);
    int nb_white_bishops = __builtin_popcountll(bitboards[BISHOP_WHITE]);
    int nb_white_rooks = __builtin_popcountll(bitboards[ROOK_WHITE]);
    int nb_white_queens = __builtin_popcountll(bitboards[QUEEN_WHITE]);
    // int nb_white_major_pieces = nb_white_rooks + nb_white_queens; // not used
    // int nb_white_minor_pieces = nb_white_knights + nb_white_bishops; // not used
    // getting the material value of the white pieces
    int white_material = nb_white_pawns * piece_evaluation_values[0] + nb_white_knights * piece_evaluation_values[1] + nb_white_bishops * piece_evaluation_values[2] + nb_white_rooks * piece_evaluation_values[3] + nb_white_queens * piece_evaluation_values[4];
    // getting how near the endgame we are with the pieces of this side : 0 with all the pieces of the start, ONE_SIDE_START_WEIGHT without any piece
    int endgame_weight_sum_white = nb_white_rooks * ROOK_ENDGAME_WEIGHT + nb_white_bishops * BISHOP_ENDGAME_WEIGHT + nb_white_knights * KNIGHT_ENDGAME_WEIGHT + nb_white_queens * QUEEN_ENDGAME_WEIGHT;
    int endgame_white_transition = max(0, ONE_SIDE_START_WEIGHT - endgame_weight_sum_white);


    // getting all the necessary info concerning the black material
    // getting the numbers of pieces
    int nb_black_pawns = __builtin_popcountll(bitboards[PAWN_BLACK]);
    int nb_black_knights = __builtin_popcountll(bitboards[KNIGHT_BLACK]);
    int nb_black_bishops = __builtin_popcountll(bitboards[BISHOP_BLACK]);
    int nb_black_rooks = __builtin_popcountll(bitboards[ROOK_BLACK]);
    int nb_black_queens = __builtin_popcountll(bitboards[QUEEN_BLACK]);
    // int nb_black_major_pieces = nb_black_rooks + nb_black_queens; // not used
    // int nb_black_minor_pieces = nb_black_knights + nb_black_bishops; // not used
    // getting the material value of the black pieces
    int black_material = nb_black_pawns * piece_evaluation_values[0] + nb_black_knights * piece_evaluation_values[1] + nb_black_bishops * piece_evaluation_values[2] + nb_black_rooks * piece_evaluation_values[3] + nb_black_queens * piece_evaluation_values[4];
    // getting how near the endgame we are with the pieces of this side : 0 with all the pieces of the start, ONE_SIDE_START_WEIGHT without any piece
    int endgame_weight_sum_black = nb_black_rooks * ROOK_ENDGAME_WEIGHT + nb_black_bishops * BISHOP_ENDGAME_WEIGHT + nb_black_knights * KNIGHT_ENDGAME_WEIGHT + nb_black_queens * QUEEN_ENDGAME_WEIGHT;
    int endgame_black_transition = max(0, ONE_SIDE_START_WEIGHT - endgame_weight_sum_black);


    // getting the phase of the game, the same for both sides : 0 with all the pieces of the start, BOTH_SIDES_START_WEIGHT without any piece
    // (with one phase for each side, the king of a side that had lost its queen went to the center in front of the queen of the opponent)
    int endgame_transition = max(0, BOTH_SIDES_START_WEIGHT - endgame_weight_sum_white - endgame_weight_sum_black);


    // getting the score of the position, it a white - black score, if the score is positive, white is winning, if it is negative, black is winning
    int score = 0;
    
    // adding the material value of the pieces
    score += white_material - black_material;

    // adding the score of the positional preferences of the pieces
    int white_piece_square_tables_score = 0;
    int black_piece_square_tables_score = 0;
    piece_square_tables_evaluation(endgame_transition, &white_piece_square_tables_score, &black_piece_square_tables_score);
    score += white_piece_square_tables_score - black_piece_square_tables_score;

    // the two next terms depend on the pieces the opponent has left, and not on the phase of the game : it's them that attack or defend a king
    // adding the mp_up_score, to see if the king is pushing the opponent king in a endgame situation
    score += mop_up_score(WHITE, white_material, black_material, endgame_black_transition); 
    score -= mop_up_score(BLACK, black_material, white_material, endgame_white_transition);

    // adding the pawn score, to see if there are passed pawns, isolated pawns, etc.
    score += evaluate_pawns(WHITE, bitboards[PAWN_WHITE], bitboards[PAWN_BLACK]);
    score -= evaluate_pawns(BLACK, bitboards[PAWN_BLACK], bitboards[PAWN_WHITE]);

    // adding the king pawn shield score, to see if the king is protected by pawns
    score += king_pawn_shield_score(WHITE, black_material, endgame_black_transition, nb_black_queens, nb_black_rooks, black_piece_square_tables_score);
    score -= king_pawn_shield_score(BLACK, white_material, endgame_white_transition, nb_white_queens, nb_white_rooks, white_piece_square_tables_score);


    // if the player playing is black, we need to change the sign of the score
    int turn_color = (game_settings->color_of_player_that_is_playing == WHITE) ? 1 : -1;
    // returning the score
    return score * turn_color;

}
