#include "Openings.h"


#define BOOK_LINE_SIZE 4096
#define POSITION_NAME_SIZE 100


// A move of the opening book, with the position where it can be played
typedef struct Book_Move {
    uint64_t position_key; // the key of the position
    int from_square;
    int to_square;
    int weight; // the more it has been played with good results, the more it's chosen
} Book_Move;


// the opening book is kept in memory, the moves of a same position are next to each other
// nothing is written on the disk, so several engines can run at the same time without disturbing each other
static Book_Move* book_moves = NULL;
static int nb_book_moves = 0;
static int nb_book_positions = 0;
// the file of the book (the path is relative to where the program is launched)
static char opening_book_path[PATH_MAX] = "Chess_Engine/Alpha_Beta/Data/Opening_Book.txt";
// the way the opening book is used
static bool is_opening_book_enabled = true;
static int opening_book_max_plies = NUMBER_OF_OPENING_MOVES;


void set_opening_book_path(const char* path){

    snprintf(opening_book_path, sizeof(opening_book_path), "%s", path);

}


void set_opening_book_usage(bool is_enabled, int max_plies){

    is_opening_book_enabled = is_enabled;
    opening_book_max_plies = int_clamp(max_plies, 0, NUMBER_OF_OPENING_MOVES);

}


int get_number_of_opening_book_positions(){

    return nb_book_positions;

}


void free_opening_book(){

    free(book_moves);
    book_moves = NULL;
    nb_book_moves = 0;
    nb_book_positions = 0;

}


// Function to turn the name of a position into a number, faster to compare (FNV-1a hash)
// the Zobrist keys aren't used here, because the book is loaded without setting its positions on the board
static uint64_t get_key_of_position_name(const char* name){

    uint64_t key = 14695981039346656037ULL;
    for (int i = 0; name[i] != '\0'; i++){
        key = (key ^ (unsigned char)name[i]) * 1099511628211ULL;
    }
    return key;

}


// Function to write the current position the way it's written in the book : the three first fields of a FEN (pieces, side to play, castling rights)
// two orders of moves that lead to the same position give the same name
static void get_position_name(char* name){

    static const char piece_letters[NUMBER_OF_BIBOARD] = {
        [PAWN_WHITE] = 'P', [KNIGHT_WHITE] = 'N', [BISHOP_WHITE] = 'B', [ROOK_WHITE] = 'R', [QUEEN_WHITE] = 'Q', [KING_WHITE] = 'K',
        [PAWN_BLACK] = 'p', [KNIGHT_BLACK] = 'n', [BISHOP_BLACK] = 'b', [ROOK_BLACK] = 'r', [QUEEN_BLACK] = 'q', [KING_BLACK] = 'k'
    };

    // the pieces, from the rank 8 to the rank 1
    for (int rank = 7; rank >= 0; rank--){
        int nb_empty_squares = 0;
        for (int file = 0; file < BOARD_SIZE; file++){
            int piece_type = get_type_of_piece(get_index(rank, file));
            if (piece_type == NOTHING){
                nb_empty_squares++;
                continue;
            }
            if (nb_empty_squares > 0){
                *name++ = '0' + nb_empty_squares;
                nb_empty_squares = 0;
            }
            *name++ = piece_letters[piece_type];
        }
        if (nb_empty_squares > 0){
            *name++ = '0' + nb_empty_squares;
        }
        *name++ = (rank > 0) ? '/' : ' ';
    }
    *name++ = (game_settings->color_of_player_that_is_playing == WHITE) ? 'w' : 'b';
    *name++ = ' ';

    // the castling rights, the rook has to be still there too (nothing is written in the log when it's captured)
    castling_rights_flags moved = (chess_log->actual_size > 0) ? chess_log->moves[chess_log->actual_size-1]->castling_rights : All_Castling_Rights;
    bool is_castling_possible = false;
    if (!is_castling_flag_set(moved, White_King_Moved_Flag | White_Rook_H_Moved_Flag) && (bitboards[ROOK_WHITE] & (1ULL << 7))){
        *name++ = 'K';
        is_castling_possible = true;
    }
    if (!is_castling_flag_set(moved, White_King_Moved_Flag | White_Rook_A_Moved_Flag) && (bitboards[ROOK_WHITE] & (1ULL << 0))){
        *name++ = 'Q';
        is_castling_possible = true;
    }
    if (!is_castling_flag_set(moved, Black_King_Moved_Flag | Black_Rook_H_Moved_Flag) && (bitboards[ROOK_BLACK] & (1ULL << 63))){
        *name++ = 'k';
        is_castling_possible = true;
    }
    if (!is_castling_flag_set(moved, Black_King_Moved_Flag | Black_Rook_A_Moved_Flag) && (bitboards[ROOK_BLACK] & (1ULL << 56))){
        *name++ = 'q';
        is_castling_possible = true;
    }
    if (!is_castling_possible){
        *name++ = '-';
    }
    *name = '\0';

}


void load_opening_book(){

    // if the book was already loaded, we start again from scratch
    free_opening_book();

    FILE* book_file = fopen(opening_book_path, "r");
    // If the file doesn't exist, we need to stop the function (the AI will simply play without the opening book)
    if (book_file == NULL) {
        fprintf(stderr, "Error: Unable to open the opening book '%s'\n", opening_book_path);
        return;
    }

    // each line is a position, followed by its moves with their weights
    char line[BOOK_LINE_SIZE];
    int capacity = 0;
    int nb_skipped_lines = 0;
    while (fgets(line, sizeof(line), book_file) != NULL){

        char pieces[POSITION_NAME_SIZE];
        char color[4];
        char castling[8];
        int text_read = 0;
        if (sscanf(line, "%80s %1s %4s%n", pieces, color, castling, &text_read) != 3 || strchr(pieces, '/') == NULL){
            nb_skipped_lines++;
            continue;
        }
        char name[POSITION_NAME_SIZE];
        snprintf(name, sizeof(name), "%s %s %s", pieces, color, castling);
        uint64_t position_key = get_key_of_position_name(name);

        int nb_moves_before = nb_book_moves;
        const char* text = line + text_read;
        char from_file, from_rank, to_file, to_rank;
        int weight = 0;
        while (sscanf(text, " %c%c%c%c %d%n", &from_file, &from_rank, &to_file, &to_rank, &weight, &text_read) == 5){
            text += text_read;
            if (from_file < 'a' || from_file > 'h' || from_rank < '1' || from_rank > '8' || to_file < 'a' || to_file > 'h' || to_rank < '1' || to_rank > '8' || weight <= 0){
                continue;
            }
            if (nb_book_moves == capacity){
                capacity = (capacity == 0) ? 1024 : 2*capacity;
                Book_Move* new_moves = realloc(book_moves, capacity*sizeof(Book_Move));
                // looking for malloc errors
                if (new_moves == NULL){
                    fprintf(stderr, "Error: memory allocation failed in load_opening_book\n");
                    fclose(book_file);
                    return;
                }
                book_moves = new_moves;
            }
            book_moves[nb_book_moves].position_key = position_key;
            book_moves[nb_book_moves].from_square = get_index(from_rank - '1', from_file - 'a');
            book_moves[nb_book_moves].to_square = get_index(to_rank - '1', to_file - 'a');
            book_moves[nb_book_moves].weight = weight;
            nb_book_moves++;
        }
        if (nb_book_moves > nb_moves_before){
            nb_book_positions++;
        }
        else {
            nb_skipped_lines++;
        }

    }

    // closing the file
    fclose(book_file);
    if (nb_skipped_lines > 0){
        fprintf(stderr, "Opening book : %d lines skipped because they weren't understood\n", nb_skipped_lines);
    }

}


move get_move_from_book(){

    // if the book isn't used, or if we're too far in the game, we need to stop the search in the opening book, because we want to test the AI, not to replicate games
    if (!is_opening_book_enabled || nb_book_moves == 0 || chess_log->actual_size >= opening_book_max_plies){
        return 0;
    }

    // looking for the first move of the current position
    char name[POSITION_NAME_SIZE];
    get_position_name(name);
    uint64_t position_key = get_key_of_position_name(name);
    int first_move = 0;
    while (first_move < nb_book_moves && book_moves[first_move].position_key != position_key){
        first_move++;
    }
    if (first_move == nb_book_moves){
        return 0;
    }

    // keeping the moves of the book that are legal : the move of the generator has the right flag (castle, en passant, ...)
    move valid_moves[max_size_valid_moves_array];
    int nb_valid_moves = generate_all_possible_moves(valid_moves);
    move possible_moves[max_size_valid_moves_array];
    int weights[max_size_valid_moves_array];
    int nb_possible_moves = 0;
    int total_weight = 0;
    for (int i = first_move; i < nb_book_moves && book_moves[i].position_key == position_key; i++){
        for (int j = 0; j < nb_valid_moves; j++){
            if (get_from_square(valid_moves[j]) == book_moves[i].from_square && get_to_square(valid_moves[j]) == book_moves[i].to_square && nb_possible_moves < max_size_valid_moves_array){
                possible_moves[nb_possible_moves] = valid_moves[j];
                weights[nb_possible_moves] = book_moves[i].weight;
                total_weight += book_moves[i].weight;
                nb_possible_moves++;
                break;
            }
        }
    }
    if (nb_possible_moves == 0){
        return 0;
    }

    // the seed is only taken once : it comes from the time in seconds, so taking it again at each move would repeat the same choices
    static bool is_seed_chosen = false;
    if (!is_seed_chosen){
        set_seed();
        is_seed_chosen = true;
    }

    // drawing a move, each one has a chance proportional to its weight
    int draw = random_int(0, total_weight - 1);
    int chosen_move = 0;
    while (draw >= weights[chosen_move]){
        draw -= weights[chosen_move];
        chosen_move++;
    }
    return possible_moves[chosen_move];

}
