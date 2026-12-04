#ifndef ROGUE_H
#define ROGUE_H

#include <ncurses.h>

#include <game.h>

// player.c functions
void init_player(Player *p, int x, int y);
// Act on one key. Each move the player makes uses up a turn, so a single
// key (like g + direction) can take several turns.
void handle_input(int input);
// Apply the worn amulet's effect for this turn; called from end_turn.
void player_tick(void);

void curses_setup(void);
// Let everything else act after the player's move: count the turn, then
// monsters, the worn amulet, and the player's view.
void end_turn(void);
// Move the player to level `depth`, building it on the first visit. Going
// down arrives on its up staircase (on level 1, the start spot); going up
// arrives on its down staircase. Monsters don't get a move.
void go_to_level(int depth);
// Show a printf-style message on the message line until the next key.
void message(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
// Clear the message line; called before each key is handled.
void clear_message(void);
void game_loop(void);

// dialogue.c: hold a conversation with `name` in a box over the bottom of
// the map, starting at tree[0], until a choice ends it or Esc is pressed.
// The caller's next redraw restores the map.
void run_dialogue(const char *name, const DialogueNode *tree);
void close_game(void);

// externs
extern Game game;

#endif
