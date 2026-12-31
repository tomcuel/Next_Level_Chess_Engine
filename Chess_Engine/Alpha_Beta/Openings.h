#ifndef __OPENINGS_H__
#define __OPENINGS_H__


#include "../Game_Treatment/Board.h"
#include "../Game_Treatment/Log.h"
#include "../Game_Treatment/Move_Generator.h"
#include "../Game_Treatment/Moves_Treatment.h"
#include "../Game_Treatment/Settings.h"
#include "../Useful/Constants.h"
#include "../Useful/Utility.h"


/////////////////////////////////////////////////////////////////////////////////////
// Openings summary
// This module is responsible for the loading and the use of the opening book (it's made by Data/build_opening_book.py)
/**
 * A summary of the supported functions is given below:
 * 
 * set_opening_book_path : Function to choose the file from which the opening book is loaded
 * set_opening_book_usage : Function to enable or disable the opening book, and to choose how many moves can be taken from it
 * get_number_of_opening_book_positions : Function to get the number of positions loaded in the opening book
 * load_opening_book : Function to load the positions of the opening book in memory, with their moves and their weights
 * free_opening_book : Function to free the opening book
 * get_move_from_book : Function to get the move from the opening book
**/
/////////////////////////////////////////////////////////////////////////////////////


/////////////////////////////////////////////////////////////////////////////////////
// Function to choose the file from which the opening book is loaded (to call before load_opening_book)
// by default it's "Chess_Engine/Alpha_Beta/Data/Opening_Book.txt", relative to where the program is launched
/**
 * @param path : the path of the file of the book, one position for each line
**/
/////////////////////////////////////////////////////////////////////////////////////
void set_opening_book_path(const char* path);


/////////////////////////////////////////////////////////////////////////////////////
// Function to enable or disable the opening book, and to choose how many moves can be taken from it
/**
 * @param is_enabled : true to use the opening book, false otherwise
 * @param max_plies : the number of half-moves of the game during which the book can be used (at most NUMBER_OF_OPENING_MOVES)
**/
/////////////////////////////////////////////////////////////////////////////////////
void set_opening_book_usage(bool is_enabled, int max_plies);


/////////////////////////////////////////////////////////////////////////////////////
// Function to get the number of positions loaded in the opening book
/**
 * @return the number of positions of the opening book (0 if it's not loaded)
**/
/////////////////////////////////////////////////////////////////////////////////////
int get_number_of_opening_book_positions();


/////////////////////////////////////////////////////////////////////////////////////
// Function to load the positions of the opening book in memory, with their moves and their weights
// the book is only read, the current position is looked for in it each time a move is asked, so there is nothing to update during the game
/////////////////////////////////////////////////////////////////////////////////////
void load_opening_book();


/////////////////////////////////////////////////////////////////////////////////////
// Function to free the opening book
/////////////////////////////////////////////////////////////////////////////////////
void free_opening_book();


/////////////////////////////////////////////////////////////////////////////////////
// Function to get a move from the opening book for the current position
// it's drawn at random, and the moves played often with good results have more chances
/**
 * @return the move from the opening book if it's in the book, else 0
**/
/////////////////////////////////////////////////////////////////////////////////////
move get_move_from_book();


#endif /* __OPENINGS_H__ */