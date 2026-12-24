#ifndef ROGUE_H
#define ROGUE_H

// Turn on ncurses' wide-character functions (cchar_t, mvadd_wch), used
// for the level map's block characters. Linux builds link -lncursesw.
#define NCURSES_WIDECHAR 1
#include <ncurses.h>

#include <game.h>

// player.c functions
void init_player(Player *p, int x, int y);
// Act on one key. Each move the player makes uses up a turn, so a single
// key (like g + direction) can take several turns.
void handle_input(int input);
// One turn of poison, hunger, regeneration and the worn amulet; called
// from end_turn.
void player_tick(void);
// How hungry the player is: 0 when not hungry, then 1 Hungry, 2 Hungrier,
// 3 Very Hungry.
int hunger_stage(void);
// The name of a hunger stage, "" for 0.
const char *hunger_name(int stage);
// The percent of max HP and of damage the player has at the current
// hunger stage: 100 when not hungry, down to 80 when very hungry.
int hunger_percent(void);
// The player's max HP after hunger. Use this, not Player.max_hp, which is
// the max HP when not hungry.
int player_max_hp(void);
// True if the player wears an amulet of ESP and it shows them monster `id`
// of the current level: one with a mind, within ESP_RANGE tiles, or
// anywhere on the level while blind. Walls don't matter.
bool player_senses(int16_t id);
// Call when the player's HP has reached 0 or less, with the message for
// that death. Returns true, leaving HP at 0, if the player really dies. A
// worn amulet of life saving is used up instead: HP goes back to the
// maximum, poison is cured, and this returns false.
bool player_dies(const char *how);

// Colour pairs, set up in curses_setup.
enum
{
  PAIR_LIT = 1,        // tiles in view
  PAIR_PEN,            // the map editor's status bar while the pen is down
  PAIR_QUARTER_HERE,   // the quarter indicator: the player's quarter,
  PAIR_QUARTER_SEEN,   // quarters explored before,
  PAIR_QUARTER_UNSEEN, // and quarters not seen yet
  PAIR_POISON,         // "Poisoned" on the status line
  PAIR_EXPLOSION,      // the flash of an explosion
  PAIR_LIGHT,          // a yellow light, and the flash of its burst
  PAIR_FIRE_YELLOW,    // fire breath, drawn in a random mix of these three
  PAIR_FIRE_ORANGE,
  PAIR_FIRE_RED,
  PAIR_SENSED,         // monsters shown by an amulet of ESP
  PAIR_SHALLOW,        // shallow water
  PAIR_DEEP            // deep water
};

void curses_setup(void);
// Let everything else act after the player's move: count the turn, then
// monsters attack or wander, then the worn amulet and the player's view.
void end_turn(void);
// Move the player to level `depth`, building it on the first visit. Going
// down arrives on its up staircase (on level 1, the start spot); going up
// arrives on its down staircase. Monsters don't get a move.
void go_to_level(int depth);
// Show a printf-style message on the message line until the next key.
// Messages from the same key add up, two spaces apart, as far as the
// line has room.
void message(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
// Clear the message line; called before each key is handled.
void clear_message(void);
// True if something has been said since the message line was cleared.
bool message_shown(void);
// The top left map tile of the screen-sized quarter holding (x, y): the
// part of the level shown while the player (or the editor's cursor) is
// there.
void view_origin(int x, int y, int *left, int *top);
// Work out what the player sees: everything in line of sight within
// FOV_RADIUS, plus tiles lit by lights they can see, or only their own
// tile while blind.
void update_view(void);
// Draw the VIEW_W by VIEW_H part of lv's map whose top left tile is
// (left, top), with its monsters, as the player has seen it. Used by the
// game and the map editor.
void draw_level(const Level *lv, int left, int top);
// Clear the screen and draw the game: the player's quarter of the map,
// the status line and the message line.
void redraw(void);
// Draw the message line.
void draw_message(void);
// 'M': the whole level at half size, then wait for any key. Takes no
// turn; the caller's next redraw restores the map.
void show_level_map(void);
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

// combat.c functions
// Walking into a hostile monster: attack it, maybe killing it. Uses a
// turn.
void player_attack(int16_t id);
// One round of monster attacks: every hostile monster next to the
// player that can act this round attacks it; called from end_turn. The
// player may die, leaving hp at 0.
void monsters_attack(void);
// Start of a turn: each shapeshifter may take a new shape.
void monsters_shapeshift(void);
// One round of breath attacks: every fire-breathing monster that can act,
// isn't next to the player and has them in a straight line within range
// may breathe at them instead of moving; called from end_turn after
// monsters_attack.
void monsters_breathe(void);
// Total experience the player needs for the next experience level, or 0
// at the highest level.
int xp_for_next_level(void);
// Percent chance that the player's attack hits.
float player_hit_chance(void);
// The wielded weapon's defense plus the worn armor's.
float player_defense(void);
// Percent chance that a monster's attack on the player hits.
float monster_hit_chance(void);
// Least and most damage one of the player's hits can do now.
void player_damage_range(int *least, int *most);
// True if a hostile monster is on one of the 8 tiles around the player.
bool hostile_next_to_player(void);
// The player tried to step onto the hidden mimic `id`: it shows itself,
// attacks at once, and the player's turn ends.
void mimic_reveal(int16_t id);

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
