#include <pthread.h>


#include "../Alpha_Beta/Evaluation.h"
#include "../Alpha_Beta/Pieces_Squares_Tables.h"
#include "../Alpha_Beta/Pre_Computed_Data.h"
#include "../Game_Treatment/Fen.h"
#include "../Useful/Constants.h"
#include "../Useful/Utility.h"


///////////////////////////////////////////////////////////////////////////////
// Tuner of the evaluation (Texel tuning) : it finds the weights that predict best the results of the games
// The evaluation is a sum of weights, each multiplied by a number that only depends on the position (its coefficient).
// The coefficients of each position are computed once, then the weights are adjusted with Newton's method.
/**
 * usage (from the Tuning folder) : ./Tuner.x <prior> <score part> <output prefix> <files of positions...>
 *
 * prior : how strongly the weights are held near their current value (in number of positions), the weights with little data don't move
 * score part : the part of the score of the search in the target (0 : only the result of the game, 1 : only the score)
 * output prefix : the new weights are written in <prefix>_tables.c and <prefix>_weights.c ("-" to write nothing)
**/
///////////////////////////////////////////////////////////////////////////////


#define NUMBER_OF_THREADS 4
#define NUMBER_OF_ITERATIONS 6
#define ONE_GAME_ASIDE 10 // one game out of 10 isn't used for the tuning, to check the weights on games they have never seen
#define COEFFICIENT_SCALE 2000 // the coefficients are kept as integers, multiplied by this number
#define MAX_COEFFICIENTS_IN_POSITION 128
#define MAX_POSITIONS 6000000
#define MAX_COEFFICIENTS 220000000LL

// the place of each group of weights
enum {
    MATERIAL = 0,
    KNIGHT_TABLE = MATERIAL + 5, // the tables of the knight, bishop, rook and queen follow each other
    KING_TABLE = KNIGHT_TABLE + 4 * NUMBER_SQUARES, // the middle game table, then the endgame table
    PAWN_TABLE = KING_TABLE + 2 * NUMBER_SQUARES,
    PASSED_PAWN = PAWN_TABLE + 2 * NUMBER_SQUARES,
    ISOLATED_PAWN = PASSED_PAWN + 7,
    PAWN_SHIELD = ISOLATED_PAWN + 9,
    UNCASTLED_KING = PAWN_SHIELD + 16,
    OPEN_FILE = UNCASTLED_KING + 1,
    MOP_UP = OPEN_FILE + 4, // it must stay the last group, because it isn't tuned (see make_newton_step)
    NUMBER_OF_WEIGHTS = MOP_UP + 2
};

typedef struct Coefficient {
    uint16_t weight;
    int16_t value;
} Coefficient;

typedef struct Position {
    long long first_coefficient;
    float result;
    float target;
    uint8_t nb_coefficients;
    bool is_aside;
} Position;

static Position* positions;
static Coefficient* coefficients;
static int nb_positions = 0;
static long long nb_coefficients = 0;
static double start_weights[NUMBER_OF_WEIGHTS];
static double weights[NUMBER_OF_WEIGHTS];
// how a score in hundredths of a pawn is turned into an expected result : 1 / (1 + exp(-scale * score))
static double scale = 0.006;


static double get_expected_result(double score) {

    return 1.0 / (1.0 + exp(-scale * score));

}


///////////////////////////////////////////////////////////////////////////////
// From a position to its coefficients
///////////////////////////////////////////////////////////////////////////////


// Function to add the coefficients of the pieces of a type in their table(s)
static void add_table_coefficients(double* values, bit_board pieces, int color, int table, double sign) {

    while (pieces) {
        int square = __builtin_ctzll(pieces);
        pieces &= pieces - 1;
        // the tables are written from the last rank to the first one, and the ones of black are the same seen from the other side
        int rank = (color == WHITE) ? 7-get_rank(square) : get_rank(square);
        values[table + 8 * rank + get_file(square)] += sign;
    }

}


// Function to add the coefficients of the king safety, the steps are the ones of king_pawn_shield_score
static void add_king_safety_coefficients(double* values, int color, double opponent_transition, int nb_opponent_queens, int nb_opponent_rooks, int opponent_PST_score, double sign) {

    if (opponent_transition >= 1.0) {
        return;
    }
    double factor = -sign * (1.0 - opponent_transition) * ((nb_opponent_queens == 0) ? 0.6 : 1.0);
    int king_square = get_king_index(bitboards, color);
    int king_file = get_file(king_square);
    bit_board friendly_pawns = bitboards[(color == WHITE) ? PAWN_WHITE : PAWN_BLACK];
    bit_board opponent_pawns = bitboards[(color == WHITE) ? PAWN_BLACK : PAWN_WHITE];

    if (king_file <= 2 || king_file >= 5) {
        const int* shield_squares = (color == WHITE) ? Pawn_Shield_Squares_White[king_square] : Pawn_Shield_Squares_Black[king_square];
        int nb_squares = 0;
        for (int i = 0; i < 6; i++) {
            nb_squares += (shield_squares[i] != -1);
        }
        int sum = 0;
        for (int i = 0; i < nb_squares / 2; i++) {
            if (!(friendly_pawns & (1ULL << shield_squares[i]))) {
                bool is_pawn_further = nb_squares > 3 && (friendly_pawns & (1ULL << shield_squares[i+3]));
                sum += king_pawn_shield_scores[is_pawn_further ? i+3 : i];
            }
        }
        values[PAWN_SHIELD + sum] += factor;
    }
    else {
        values[UNCASTLED_KING] += factor * int_clamp(opponent_PST_score + 10, 0, 130) / 130;
    }

    if (nb_opponent_rooks > 1 || (nb_opponent_rooks > 0 && nb_opponent_queens > 0)) {
        for (int file = max(0, king_file-1); file <= min(7, king_file+1); file++) {
            bit_board file_mask = File_A_mask << file;
            int is_king_file = (file == king_file);
            if ((opponent_pawns & file_mask) == 0) {
                values[OPEN_FILE + 2 * is_king_file] += factor;
                if ((friendly_pawns & file_mask) == 0) {
                    values[OPEN_FILE + 2 * is_king_file + 1] += factor;
                }
            }
        }
    }

}


// Function to compute the coefficients of the current position, seen from white
// it must follow evaluate : the sum of the coefficients multiplied by the weights is compared to it for each position
static void compute_coefficients(double* values) {

    static const int phase_weights[5] = {0, 10, 10, 20, 45};
    memset(values, 0, NUMBER_OF_WEIGHTS * sizeof(double));
    int material[2] = {0, 0};
    int transition[2] = {125, 125};
    int counts[2][5];
    for (int color = WHITE; color <= BLACK; color++) {
        for (int type = 0; type < 5; type++) {
            counts[color][type] = __builtin_popcountll(bitboards[color * number_of_bitboards_per_color + type]);
            material[color] += counts[color][type] * piece_evaluation_values[type];
            transition[color] -= counts[color][type] * phase_weights[type];
        }
    }
    int shared_transition = max(0, transition[WHITE] + transition[BLACK]);
    double endgame = shared_transition / 250.0;
    int piece_square_tables_scores[2] = {0, 0};
    piece_square_tables_evaluation(shared_transition, &piece_square_tables_scores[WHITE], &piece_square_tables_scores[BLACK]);

    for (int color = WHITE; color <= BLACK; color++) {
        double sign = (color == WHITE) ? 1.0 : -1.0;
        int opponent = 1-color;
        const bit_board* pieces = &bitboards[color * number_of_bitboards_per_color];
        double opponent_transition = max(0, transition[opponent]) / 125.0;

        for (int type = 0; type < 5; type++) {
            values[MATERIAL + type] += sign * counts[color][type];
        }
        for (int type = KNIGHT_WHITE; type <= QUEEN_WHITE; type++) {
            add_table_coefficients(values, pieces[type], color, KNIGHT_TABLE + (type - KNIGHT_WHITE) * NUMBER_SQUARES, sign);
        }
        add_table_coefficients(values, pieces[KING_WHITE], color, KING_TABLE, sign * (1.0 - endgame));
        add_table_coefficients(values, pieces[KING_WHITE], color, KING_TABLE + NUMBER_SQUARES, sign * endgame);
        add_table_coefficients(values, pieces[PAWN_WHITE], color, PAWN_TABLE, sign * (1.0 - endgame));
        add_table_coefficients(values, pieces[PAWN_WHITE], color, PAWN_TABLE + NUMBER_SQUARES, sign * endgame);

        // the pawns
        bit_board opponent_pawns = bitboards[opponent * number_of_bitboards_per_color + PAWN_WHITE];
        int nb_isolated_pawns = 0;
        for (bit_board pawns = pieces[PAWN_WHITE]; pawns; pawns &= pawns - 1) {
            int square = __builtin_ctzll(pawns);
            if ((opponent_pawns & get_pawn_mask(square, pieces[PAWN_WHITE], color)) == 0) {
                values[PASSED_PAWN + ((color == WHITE) ? 7-get_rank(square) : get_rank(square))] += sign;
            }
            nb_isolated_pawns += ((pieces[PAWN_WHITE] & get_adjacent_file_mask(get_file(square))) == 0);
        }
        values[ISOLATED_PAWN + nb_isolated_pawns] += sign;

        // the kings
        if (material[color] > material[opponent] + 2 * piece_evaluation_values[0] && 10 * max(0, transition[opponent]) > 3 * 125) {
            int king = get_king_index(bitboards, color);
            int opponent_king = get_king_index(bitboards, opponent);
            values[MOP_UP] += sign * opponent_transition * (14 - Orthogonal_Distance[king][opponent_king]);
            values[MOP_UP + 1] += sign * opponent_transition * Centre_Manhattan_Distance[opponent_king];
        }
        add_king_safety_coefficients(values, color, opponent_transition, counts[opponent][4], counts[opponent][3], piece_square_tables_scores[opponent], sign);
    }

    // no isolated pawn and a full shield are the references of the two tables, they stay at 0
    values[ISOLATED_PAWN] = 0;
    values[PAWN_SHIELD] = 0;

}


// Function to put the weights of the engine in one array
static void read_weights_of_engine() {

    const int (*piece_tables[4])[BOARD_SIZE] = {whiteKnight_PST, whiteBishop_PST, whiteRook_PST, whiteQueen_PST};
    for (int i = 0; i < 5; i++) start_weights[MATERIAL + i] = piece_evaluation_values[i];
    for (int i = 0; i < NUMBER_SQUARES; i++) {
        int row = i / 8;
        int file = i % 8;
        for (int type = 0; type < 4; type++) {
            start_weights[KNIGHT_TABLE + type * NUMBER_SQUARES + i] = piece_tables[type][row][file];
        }
        start_weights[KING_TABLE + i] = whiteKing_PST[row][file];
        start_weights[KING_TABLE + NUMBER_SQUARES + i] = whiteKing_PST_end[row][file];
        start_weights[PAWN_TABLE + i] = whitePawn_PST[row][file];
        start_weights[PAWN_TABLE + NUMBER_SQUARES + i] = whitePawn_PST_end[row][file];
    }
    for (int i = 0; i < 7; i++) start_weights[PASSED_PAWN + i] = passed_pawn_bonuses[i];
    for (int i = 0; i < 9; i++) start_weights[ISOLATED_PAWN + i] = isolated_pawn_penalty_by_count[i];
    for (int i = 0; i < 16; i++) start_weights[PAWN_SHIELD + i] = pawn_shield_penalties[i];
    start_weights[UNCASTLED_KING] = uncastled_king_penalty_max;
    for (int i = 0; i < 4; i++) start_weights[OPEN_FILE + i] = open_file_penalties[i / 2][i % 2];
    for (int i = 0; i < 2; i++) start_weights[MOP_UP + i] = mop_up_weights[i];

}


// Function to read a file of positions, and to compare the sum of the coefficients to the evaluation of the engine for each of them
static bool read_positions(const char* path, int* nb_games, double* max_difference) {

    FILE* file = fopen(path, "r");
    if (file == NULL) {
        printf("the file %s can't be opened\n", path);
        return false;
    }
    char line[256];
    int previous_game = -1;
    double values[NUMBER_OF_WEIGHTS];
    while (fgets(line, sizeof(line), file) != NULL && nb_positions < MAX_POSITIONS && nb_coefficients + MAX_COEFFICIENTS_IN_POSITION < MAX_COEFFICIENTS) {
        char pieces_text[100];
        char color;
        float result;
        int score;
        int game;
        // the last line can be cut if the generator was stopped
        if (strchr(line, '\n') == NULL || sscanf(line, "%99s %c %f %d %d", pieces_text, &color, &result, &score, &game) != 5) {
            continue;
        }
        if (game != previous_game) {
            previous_game = game;
            (*nb_games)++;
        }
        char fen[128];
        snprintf(fen, sizeof(fen), "%s %c - - 0 1", pieces_text, color);
        if (!set_position_from_fen(fen)) {
            printf("wrong position : %s\n", fen);
            return false;
        }
        compute_coefficients(values);

        Position* position = &positions[nb_positions++];
        position->first_coefficient = nb_coefficients;
        position->result = result;
        position->target = score; // turned into an expected result when the scale is known
        position->nb_coefficients = 0;
        position->is_aside = (*nb_games % ONE_GAME_ASIDE == 0);
        double sum = 0;
        for (int i = 0; i < NUMBER_OF_WEIGHTS; i++) {
            if (values[i] != 0) {
                coefficients[nb_coefficients].weight = i;
                coefficients[nb_coefficients++].value = (int16_t)lround(values[i] * COEFFICIENT_SCALE);
                position->nb_coefficients++;
                sum += values[i] * start_weights[i];
            }
        }
        double difference = fabs(sum - ((color == 'w') ? evaluate() : -evaluate()));
        if (difference > *max_difference) {
            *max_difference = difference;
        }
    }
    fclose(file);
    return true;

}


///////////////////////////////////////////////////////////////////////////////
// Adjusting the weights
///////////////////////////////////////////////////////////////////////////////


static double get_score(const Position* position) {

    double score = 0;
    const Coefficient* first = &coefficients[position->first_coefficient];
    for (int i = 0; i < position->nb_coefficients; i++) {
        score += weights[first[i].weight] * first[i].value;
    }
    return score / COEFFICIENT_SCALE;

}


// Function to get the error of the current weights on the results of the games (the mean squared difference), on the games tuned or on the ones kept aside
static double get_error(bool is_aside) {

    double error = 0;
    int nb = 0;
    for (int i = 0; i < nb_positions; i++) {
        if (positions[i].is_aside == is_aside) {
            double difference = positions[i].result - get_expected_result(get_score(&positions[i]));
            error += difference * difference;
            nb++;
        }
    }
    return (nb > 0) ? error / nb : 0;

}


// the slopes of the error for each weight and for each pair of weights, computed by each thread on its part of the positions
typedef struct Slopes {
    int first_position;
    int last_position;
    double gradient[NUMBER_OF_WEIGHTS];
    double hessian[NUMBER_OF_WEIGHTS][NUMBER_OF_WEIGHTS];
} Slopes;
static Slopes slopes[NUMBER_OF_THREADS];


static void* compute_slopes(void* argument) {

    Slopes* part = (Slopes*)argument;
    memset(part->gradient, 0, sizeof(part->gradient));
    memset(part->hessian, 0, sizeof(part->hessian));
    for (int p = part->first_position; p < part->last_position; p++) {
        const Position* position = &positions[p];
        if (position->is_aside) {
            continue;
        }
        double expected = get_expected_result(get_score(position));
        double first_slope = (expected - position->target) * scale / COEFFICIENT_SCALE;
        double second_slope = expected * (1.0 - expected) * scale * scale / ((double)COEFFICIENT_SCALE * COEFFICIENT_SCALE);
        const Coefficient* first = &coefficients[position->first_coefficient];
        for (int i = 0; i < position->nb_coefficients; i++) {
            part->gradient[first[i].weight] += first_slope * first[i].value;
            double slope_i = second_slope * first[i].value;
            double* row = part->hessian[first[i].weight];
            // the coefficients are sorted by weight, so only one half of the table is filled
            for (int j = 0; j <= i; j++) {
                row[first[j].weight] += slope_i * first[j].value;
            }
        }
    }
    return NULL;

}


// Function to make one step of Newton's method : it goes to the lowest point of the curve that has the same slopes as the error
// prior_strength holds the weights near their value at the start, and it makes the solution unique
// (adding a constant to all the squares of the king changes nothing for example)
static void make_newton_step(double prior_strength) {

    pthread_t threads[NUMBER_OF_THREADS];
    for (int t = 0; t < NUMBER_OF_THREADS; t++) {
        slopes[t].first_position = (long long)nb_positions * t / NUMBER_OF_THREADS;
        slopes[t].last_position = (long long)nb_positions * (t + 1) / NUMBER_OF_THREADS;
        pthread_create(&threads[t], NULL, compute_slopes, &slopes[t]);
    }
    for (int t = 0; t < NUMBER_OF_THREADS; t++) {
        pthread_join(threads[t], NULL);
    }
    double (*matrix)[NUMBER_OF_WEIGHTS] = slopes[0].hessian;
    double* step = slopes[0].gradient;
    for (int i = 0; i < NUMBER_OF_WEIGHTS; i++) {
        for (int t = 1; t < NUMBER_OF_THREADS; t++) {
            step[i] += slopes[t].gradient[i];
            for (int j = 0; j <= i; j++) {
                matrix[i][j] += slopes[t].hessian[i][j];
            }
        }
        step[i] += prior_strength * (weights[i] - start_weights[i]);
        matrix[i][i] += prior_strength;
    }
    // the mop up isn't tuned : it's there to make progress in a game already won, and the results can't say anything about it
    // (they are the same whether the mate comes in 10 moves or in 40, so its weights went to values that didn't push the king to the edge anymore)
    for (int i = MOP_UP; i < NUMBER_OF_WEIGHTS; i++) {
        step[i] = 0;
        for (int j = 0; j < i; j++) {
            matrix[i][j] = 0;
        }
        matrix[i][i] = 1;
    }

    // solving matrix * step = gradient (Cholesky decomposition)
    for (int i = 0; i < NUMBER_OF_WEIGHTS; i++) {
        for (int j = 0; j <= i; j++) {
            double sum = matrix[i][j];
            for (int k = 0; k < j; k++) {
                sum -= matrix[i][k] * matrix[j][k];
            }
            matrix[i][j] = (i == j) ? sqrt(sum) : sum / matrix[j][j];
        }
    }
    for (int i = 0; i < NUMBER_OF_WEIGHTS; i++) {
        for (int k = 0; k < i; k++) {
            step[i] -= matrix[i][k] * step[k];
        }
        step[i] /= matrix[i][i];
    }
    for (int i = NUMBER_OF_WEIGHTS - 1; i >= 0; i--) {
        for (int k = i + 1; k < NUMBER_OF_WEIGHTS; k++) {
            step[i] -= matrix[k][i] * step[k];
        }
        step[i] /= matrix[i][i];
        weights[i] -= step[i];
    }

}


// Function to find the scale that makes the current evaluation predict best the results, it's then kept for the whole tuning
// (without it, all the weights could be doubled, and the margins of the search wouldn't mean the same thing anymore)
static void fit_scale() {

    double low = 0.001;
    double high = 0.02;
    for (int i = 0; i < 20; i++) {
        double first = low + (high - low) / 3;
        double second = high - (high - low) / 3;
        scale = first;
        double first_error = get_error(false);
        scale = second;
        double second_error = get_error(false);
        if (first_error < second_error) {
            high = second;
        }
        else {
            low = first;
        }
    }
    scale = (low + high) / 2;

}


///////////////////////////////////////////////////////////////////////////////
// Writing the weights, as they are in the code of the engine
///////////////////////////////////////////////////////////////////////////////


static void write_table(FILE* file, const char* color, const char* name, int table) {

    char start[100];
    snprintf(start, sizeof(start), "const int %s%s[BOARD_SIZE][BOARD_SIZE] = {", color, name);
    fprintf(file, "%s", start);
    for (int row = 0; row < 8; row++) {
        // the table of black is the one of white seen from the other side
        int row_of_white = (color[0] == 'w') ? row : 7-row;
        if (row > 0) {
            fprintf(file, "%*s", (int)strlen(start), "");
        }
        for (int column = 0; column < 8; column++) {
            fprintf(file, "%s%4d", (column == 0) ? "{" : ",", (int)weights[table + 8 * row_of_white + column]);
        }
        fprintf(file, (row < 7) ? "},\n" : "}};\n");
    }

}


static void write_array(FILE* file, const char* name, int first, int size) {

    fprintf(file, "const int %s[%d] = {", name, size);
    for (int i = 0; i < size; i++) {
        fprintf(file, "%s%d", (i == 0) ? "" : ", ", (int)weights[first + i]);
    }
    fprintf(file, "};\n");

}


static bool write_weights(const char* prefix) {

    char path[512];
    snprintf(path, sizeof(path), "%s_tables.c", prefix);
    FILE* file = fopen(path, "w");
    if (file == NULL) {
        return false;
    }
    fprintf(file, "#include \"Pieces_Squares_Tables.h\"\n");
    const char* names[8] = {"Knight_PST", "Bishop_PST", "Rook_PST", "Queen_PST", "King_PST", "King_PST_end", "Pawn_PST", "Pawn_PST_end"};
    for (int i = 0; i < 8; i++) {
        for (int color = WHITE; color <= BLACK; color++) {
            fprintf(file, "\n\n");
            write_table(file, (color == WHITE) ? "white" : "black", names[i], KNIGHT_TABLE + i * NUMBER_SQUARES);
        }
    }
    fclose(file);

    snprintf(path, sizeof(path), "%s_weights.c", prefix);
    file = fopen(path, "w");
    if (file == NULL) {
        return false;
    }
    write_array(file, "piece_evaluation_values", MATERIAL, 5);
    write_array(file, "passed_pawn_bonuses", PASSED_PAWN, 7);
    write_array(file, "isolated_pawn_penalty_by_count", ISOLATED_PAWN, 9);
    write_array(file, "pawn_shield_penalties", PAWN_SHIELD, 16);
    fprintf(file, "const int uncastled_king_penalty_max = %d;\n", (int)weights[UNCASTLED_KING]);
    fprintf(file, "const int open_file_penalties[2][2] = {{%d, %d}, {%d, %d}};\n", (int)weights[OPEN_FILE], (int)weights[OPEN_FILE+1], (int)weights[OPEN_FILE+2], (int)weights[OPEN_FILE+3]);
    write_array(file, "mop_up_weights", MOP_UP, 2);
    fclose(file);
    return true;

}


int main (int argc, char* argv[]) {

    if (argc < 5) {
        printf("usage : %s <prior> <score part> <output prefix> <files of positions...>\n", argv[0]);
        return EXIT_FAILURE;
    }
    double prior = atof(argv[1]);
    double score_part = atof(argv[2]);
    const char* prefix = argv[3];

    create_game_settings();
    init_bitboards();
    create_log();
    create_bitboards_log();
    create_captured_pieces_and_score();
    initialize_pre_computed_data();
    initialize_random_transposition_tables();
    initialize_attacks();
    read_weights_of_engine();
    memcpy(weights, start_weights, sizeof(weights));

    // the memory is only really taken when it's written, so it can be asked for the biggest number of positions
    positions = malloc(MAX_POSITIONS * sizeof(Position));
    coefficients = malloc(MAX_COEFFICIENTS * sizeof(Coefficient));
    if (positions == NULL || coefficients == NULL) {
        printf("not enough memory\n");
        return EXIT_FAILURE;
    }

    int nb_games = 0;
    double max_difference = 0;
    for (int i = 4; i < argc; i++) {
        if (!read_positions(argv[i], &nb_games, &max_difference)) {
            return EXIT_FAILURE;
        }
    }
    printf("%d games, %d positions, %.1f coefficients for each\n", nb_games, nb_positions, (double)nb_coefficients / max(1, nb_positions));
    printf("biggest difference with evaluate : %.2f\n", max_difference);
    // evaluate rounds 5 terms of each side to an integer, a bigger difference means that compute_coefficients doesn't follow it anymore
    if (max_difference > 10) {
        printf("Error : the coefficients don't give back the evaluation of the engine\n");
        return EXIT_FAILURE;
    }

    fit_scale();
    printf("scale %.5f\n", scale);
    for (int i = 0; i < nb_positions; i++) {
        positions[i].target = (1.0 - score_part) * positions[i].result + score_part * get_expected_result(positions[i].target);
    }

    printf("current weights : error %.6f, on the games kept aside %.6f\n", get_error(false), get_error(true));
    // the prior is given in positions : it holds a weight as much as this number of balanced positions where its coefficient is 1
    double prior_strength = prior * 0.25 * scale * scale;
    for (int i = 0; i < NUMBER_OF_ITERATIONS; i++) {
        make_newton_step(prior_strength);
    }
    printf("new weights     : error %.6f, on the games kept aside %.6f\n", get_error(false), get_error(true));
    for (int i = 0; i < NUMBER_OF_WEIGHTS; i++) {
        weights[i] = round(weights[i]);
    }
    printf("once rounded    : error %.6f, on the games kept aside %.6f\n", get_error(false), get_error(true));

    if (strcmp(prefix, "-") != 0 && !write_weights(prefix)) {
        printf("the weights can't be written in %s\n", prefix);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;

}
