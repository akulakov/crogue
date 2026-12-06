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

// Colour pairs, set up in curses_setup.
enum
{
  PAIR_LIT = 1,        // tiles in view
  PAIR_FRAME           // the map editor's pen-down frame
};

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
// True if something has been said since the message line was cleared.
bool message_shown(void);
// Draw lv's map and monsters as the player has seen them, from the top
// left of the screen. Used by the game and the map editor.
void draw_level(const Level *lv);
// Draw the message line.
void draw_message(void);
void game_loop(void);

void close_game(void);

// talk.c functions
// 'c': the first neighbour with lines says a random one. Takes no turn.
void chat(void);
// 't': hold a conversation with the first neighbour that has one. Takes
// no turn.
void talk(void);
// Let at most one monster in view make a remark of its own; called from
// end_turn.
void monsters_remark(void);
// Hold a conversation with `name` in a box over the bottom of the map,
// starting at tree[0], until a choice ends it or Esc is pressed. The
// caller's next redraw restores the map.
void run_dialogue(const char *name, const DialogueNode *tree);

// editor.c functions
// Run the map editor until the user quits; started with -e. Opens the
// map file at path, or starts a new map to be saved there if there's no
// such file; with path NULL it starts a new map.
void run_editor(const char *path);

// save.c functions
// Where the game is saved, in the directory the game is run from.
#define SAVE_PATH "crogue.sav"

typedef enum
{
  LOAD_OK,
  LOAD_NONE,           // there is no save
  LOAD_FAILED          // there is one, but it can't be loaded; see err
} LoadResult;

// Write the whole game to path, replacing any save there only once the
// new one is complete. Returns false, with the reason in err, on failure.
bool game_save(const char *path, char *err, size_t err_size);
// Read a game saved by game_save into `game`. On failure `game` is left
// as it was.
LoadResult game_load(const char *path, char *err, size_t err_size);

// externs
extern Game game;

#endif
