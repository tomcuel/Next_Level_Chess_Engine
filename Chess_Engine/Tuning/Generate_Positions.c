#include <fcntl.h>


#include "../Alpha_Beta/Openings.h"
#include "../Alpha_Beta/Pre_Computed_Data.h"
#include "../Alpha_Beta/Search.h"
#include "../Alpha_Beta/Transposition_Table.h"
#include "../Game_Treatment/Fen.h"
#include "../Game_Treatment/Move_Generator.h"
#include "../Game_Treatment/Moves_Treatment.h"
#include "../Useful/Constants.h"
#include "../Useful/Utility.h"


///////////////////////////////////////////////////////////////////////////////
// Generator of positions : the engine plays fast games against itself, and the quiet positions are written with the result of their game
// The games are played to the end (no resignation), so the endgames are in the positions too
/**
 * usage (from the Tuning folder) : ./Generate_Positions.x <output file> <duration in seconds> <seed> [nodes for each move]
 *
 * a line for each position : <pieces, as in a FEN> <w or b, the side to play> <result> <score> <number of the game>
 * the result (1, 0.5 or 0) and the score of the search (in hundredths of a pawn) are both seen from white
**/
///////////////////////////////////////////////////////////////////////////////


#define NUMBER_OF_BOOK_PLIES 8 // the first moves come from the opening book
#define NUMBER_OF_RANDOM_PLIES 4 // then these ones are random, to have games that are all different
#define MAX_STARTING_SCORE 300 // a game that starts with a bigger advantage is thrown away, its result is already known
#define MAX_PLIES_IN_GAME 600
#define HARD_LIMIT_FACTOR 8 // a depth that takes too long is stopped after this number of times the nodes given
#define GAME_TEXT_SIZE (MAX_PLIES_IN_GAME * 100)


// the soft limit of a search : no new depth is started after this number of nodes
static long long nodes_for_each_move = 5000;


// Function called after each depth, to stop the search when it has visited enough positions
static void stop_after_enough_nodes(int depth, int score, move best_move_found) {

    (void)depth;
    (void)score;
    (void)best_move_found;
    if (search_statistics.nodes >= nodes_for_each_move) {
        is_search_stop_requested = true;
    }

}


// Function to write the pieces of the current position as in a FEN
static void get_pieces_text(char* text) {

    const char piece_letters[] = "PNBRQK.pnbrqk.";
    for (int rank = 7; rank >= 0; rank--) {
        int nb_empty_squares = 0;
        for (int file = 0; file < 8; file++) {
            int piece_type = get_type_of_piece(get_index(rank, file));
            if (piece_type == NOTHING) {
                nb_empty_squares++;
                continue;
            }
            if (nb_empty_squares > 0) {
                *text++ = '0' + nb_empty_squares;
                nb_empty_squares = 0;
            }
            *text++ = piece_letters[piece_type];
        }
        if (nb_empty_squares > 0) {
            *text++ = '0' + nb_empty_squares;
        }
        if (rank > 0) {
            *text++ = '/';
        }
    }
    *text = '\0';

}


// Function to play the first moves of a game (the opening book, then random moves), it returns false if the game ends during them
static bool play_opening() {

    set_start_position();
    move move_value;
    while (!is_move_null(move_value = get_move_from_book())) {
        make_move_AI(move_value);
    }
    for (int i = 0; i < NUMBER_OF_RANDOM_PLIES; i++) {
        move valid_moves[max_size_valid_moves_array];
        int nb_moves = generate_all_possible_moves(valid_moves);
        if (nb_moves == 0) {
            return false;
        }
        make_move_AI(valid_moves[random_int(0, nb_moves - 1)]);
    }
    return true;

}


// Function to play a game and to write its quiet positions, it returns their number (-1 if the game is thrown away)
static int play_game(FILE* output, int game_number) {

    // the lines are kept until the end, because the result isn't known before it
    static char lines[MAX_PLIES_IN_GAME + 1][100];
    int nb_lines = 0;
    // the keys of the positions since the last capture or pawn move, to see the repetitions
    bit_board keys[128];
    int nb_keys = 0;
    const char* result = "0.5";

    reset_transposition_tables();
    reset_quiet_moves_ordering();
    if (!play_opening()) {
        return -1;
    }

    for (int ply = 0; ply < MAX_PLIES_IN_GAME; ply++) {

        int color = game_settings->color_of_player_that_is_playing;
        bool is_in_check = (is_check(color, bitboards) == CHECK);

        // looking if the game is over
        move valid_moves[max_size_valid_moves_array];
        if (generate_all_possible_moves(valid_moves) == 0) {
            if (is_in_check) {
                result = (color == WHITE) ? "0" : "1";
            }
            break;
        }
        bit_board key = get_zobrist_key();
        int nb_repetitions = 0;
        for (int i = 0; i < nb_keys; i++) {
            nb_repetitions += (keys[i] == key);
        }
        if (nb_repetitions >= 2 || nb_keys >= 100 || is_draw_forced_by_insuffisant_material()) {
            break;
        }
        keys[nb_keys++] = key;

        // searching the move
        move best_move_found = 0;
        int score = 0;
        int depth_reached = 0;
        is_search_stop_requested = false;
        run_iterative_deepening(&best_move_found, &score, &depth_reached);
        if (is_move_null(best_move_found)) {
            return -1;
        }
        if (ply == 0 && abs(score) > MAX_STARTING_SCORE) {
            return -1;
        }

        // the evaluation is only used on quiet positions (the quiescence search deals with the captures), so only them are kept
        int flag = get_flag(best_move_found);
        bool is_capture = will_capture(color, bitboards, get_to_square(best_move_found)) || flag == En_Passant_Flag;
        if (!is_in_check && !is_capture && !is_promotion_flag(flag) && abs(score) < IMMEDIATE_MATE_SCORE - 1000) {
            char pieces_text[80];
            get_pieces_text(pieces_text);
            snprintf(lines[nb_lines], sizeof(lines[nb_lines]), "%s %c", pieces_text, (color == WHITE) ? 'w' : 'b');
            // the score is put after the end of the text, to write the result between them at the end of the game
            snprintf(lines[nb_lines] + strlen(lines[nb_lines]) + 1, 12, "%d", (color == WHITE) ? score : -score);
            nb_lines++;
        }

        int piece_type = get_type_of_piece(get_from_square(best_move_found));
        if (is_capture || piece_type == PAWN_WHITE || piece_type == PAWN_BLACK) {
            nb_keys = 0;
        }
        make_move_AI(best_move_found);

    }

    // the whole game is written at once, so the file is still right if the program is stopped
    static char text[GAME_TEXT_SIZE + 1];
    size_t size = 0;
    for (int i = 0; i < nb_lines; i++) {
        size += snprintf(text + size, sizeof(text) - size, "%s %s %s %d\n", lines[i], result, lines[i] + strlen(lines[i]) + 1, game_number);
    }
    fwrite(text, 1, size, output);
    fflush(output);
    return nb_lines;

}


int main (int argc, char* argv[]) {

    if (argc < 4) {
        fprintf(stderr, "usage : %s <output file> <duration in seconds> <seed> [nodes for each move]\n", argv[0]);
        return EXIT_FAILURE;
    }
    int duration_ms = atoi(argv[2]) * 1000;
    set_fixed_seed((unsigned int)atoi(argv[3]));
    if (argc > 4) {
        nodes_for_each_move = atoll(argv[4]);
    }
    FILE* output = fopen(argv[1], "w");
    if (output == NULL) {
        fprintf(stderr, "the file %s can't be opened\n", argv[1]);
        return EXIT_FAILURE;
    }
    setvbuf(output, NULL, _IOFBF, GAME_TEXT_SIZE + 1);
    // the debug texts of the engine (its printf) are thrown away
    int null_file = open("/dev/null", O_WRONLY);
    dup2(null_file, STDOUT_FILENO);

    // initialization of the engine
    create_game_settings();
    init_bitboards();
    create_log();
    create_bitboards_log();
    create_captured_pieces_and_score();
    initialize_pre_computed_data();
    initialize_random_transposition_tables();
    initialize_transposition_tables(4); // small, because it's emptied before each game
    initialize_attacks();
    set_opening_book_path("../Alpha_Beta/Data/Opening_in_Games.txt");
    set_start_position();
    load_opening_book();
    set_opening_book_usage(true, NUMBER_OF_BOOK_PLIES);
    if (get_number_of_opening_book_lines() == 0) {
        fprintf(stderr, "no opening book, the program must be launched from the Tuning folder\n");
        return EXIT_FAILURE;
    }

    // the searches are limited by the nodes and not by the time, so the games don't depend on the speed of the computer
    forced_think_time_in_ms = INT_MAX;
    forced_max_nodes = HARD_LIMIT_FACTOR * nodes_for_each_move;
    search_iteration_callback = stop_after_enough_nodes;

    int start = get_time_ms();
    int nb_games = 0;
    long long nb_positions = 0;
    while (get_time_ms() - start < duration_ms) {
        int nb_new_positions = play_game(output, nb_games);
        if (nb_new_positions >= 0) {
            nb_games++;
            nb_positions += nb_new_positions;
        }
    }
    fprintf(stderr, "%s : %d games, %lld positions\n", argv[1], nb_games, nb_positions);
    fclose(output);
    return EXIT_SUCCESS;

}
