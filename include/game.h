#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAP_W        80
#define MAP_H        21
#define MAX_MONSTERS 64
#define MAX_ITEMS    128
#define MAX_ROOMS    6
#define MAX_DEPTH    10   // levels in the dungeon
#define NONE         (-1)

typedef enum
{
  T_WALL,
  T_FLOOR,             // room floor
  T_CORRIDOR,
  T_DOOR,
  T_STAIRS_UP,
  T_STAIRS_DOWN
} Terrain;

typedef struct
{
  uint8_t terrain;     // a Terrain value
  bool    explored;    // player has seen it before
  bool    visible;     // in view this turn
  int16_t monster;     // index into monsters[], or NONE
  int16_t first_item;  // head of this tile's item pile, or NONE
} Tile;

typedef enum
{
  M_GOBLIN,
  M_HELIOS,            // a goblin called Helios, who can talk
  M_ORC,
  M_TROLL,
  M_COUNT              // number of monster types; keep last
} MonsterKind;

// Most replies the player can pick from at one point in a conversation.
#define MAX_CHOICES 4
// A Choice.next that ends the conversation.
#define DIALOGUE_END (-1)

// One thing the player can say, and where the conversation goes next.
typedef struct
{
  const char *text;    // what the player says; NULL marks an unused slot
  int         next;    // index of the node the NPC answers with, or
                       // DIALOGUE_END
} Choice;

// One step of a conversation: what the NPC says, then the player's
// replies. A tree is an array of these, starting at index 0; every node
// needs at least one choice. Keep `npc` to about 3 lines of 76 columns.
typedef struct
{
  const char *npc;
  Choice      choices[MAX_CHOICES];
} DialogueNode;

// Stats shared by every monster of one kind.
typedef struct
{
  const char *name;
  char        glyph;
  int         max_hp;
  // Things it can say, ending with NULL; NULL if it can't talk.
  const char *const *lines;
  // A conversation tree for the c command, used instead of `lines`; NULL
  // if it has none.
  const DialogueNode *dialogue;
  // How often it turns up on new levels compared with other kinds; 0
  // for monsters placed by hand, like Helios.
  int         frequency;
} MonsterType;

extern const MonsterType monster_types[M_COUNT];

// Helios's random lines and conversation, in npc_text.c.
extern const char *const helios_lines[];
extern const DialogueNode helios_talk[];

typedef struct
{
  bool    alive;       // is this slot in use?
  uint8_t type;        // a MonsterKind, index into monster_types[]
  int     x;
  int     y;
  int     hp;
} Monster;

// Every concrete item, in one flat list. Its class and subtype are in
// its item_types[] row.
typedef enum
{
  I_COIN,              // a pile of crowns
  I_FETISH_HEALTH,     // amulet: regenerates HP while worn
  I_COUNT              // number of item types; keep last
} ItemKind;

typedef enum
{
  IC_COIN,
  IC_AMULET
} ItemClass;

// Kinds of amulet, for ItemType.subtype.
typedef enum
{
  AM_NONE,             // not an amulet
  AM_FETISH
} AmuletKind;

// What an item does while worn.
typedef enum
{
  FX_NONE,
  FX_REGEN             // 1 HP every `period` turns
} Effect;

// What every item of one kind looks like and does.
typedef struct
{
  const char *name;
  char        glyph;
  uint8_t     item_class;  // an ItemClass
  uint8_t     subtype;     // an AmuletKind for amulets, else AM_NONE
  uint8_t     effect;      // an Effect, while worn
  int         period;      // FX_REGEN: turns per HP
} ItemType;

extern const ItemType item_types[I_COUNT];

typedef struct
{
  bool    used;        // is this slot in use?
  uint8_t type;        // an ItemKind, index into item_types[]
  int     x;
  int     y;
  int     count;       // how many are in this stack, e.g. crowns in a pile
  int16_t next;        // next item on the same tile, or NONE
} Item;

// Inventory slots, one per letter a to z.
#define PACK_SIZE 26

// Corners of a room's floor area, as bits for Room.rounded.
enum
{
  CORNER_TOP_LEFT     = 1,
  CORNER_TOP_RIGHT    = 2,
  CORNER_BOTTOM_LEFT  = 4,
  CORNER_BOTTOM_RIGHT = 8,
  CORNER_ALL          = 15
};

// A room's floor area; its walls are the tiles just outside it. Each
// rounded corner tile of that area is rock, not floor.
typedef struct
{
  int     x;
  int     y;
  int     w;
  int     h;
  uint8_t rounded;     // CORNER_ bits for the rounded corners
} Room;

typedef struct
{
  Tile    tiles[MAP_H][MAP_W];  // access as tiles[y][x]
  Monster monsters[MAX_MONSTERS];
  Item    items[MAX_ITEMS];
  Room    rooms[MAX_ROOMS];
  int     room_count;           // always at least 1 after level_init
  // The up staircase; on the first level, which has none, where the
  // player starts.
  int     up_x;
  int     up_y;
  // The down staircase, or NONE on the deepest level.
  int     down_x;
  int     down_y;
} Level;

typedef struct
{
  int x;
  int y;
  int hp;
  int max_hp;
  int crowns;          // coins carried
  // Carried items, kept here rather than in a Level so they travel
  // between levels. Only `used`, `type` and `count` matter in the pack.
  Item    pack[PACK_SIZE];
  int16_t amulet;      // pack slot of the worn amulet, or NONE
} Player;

typedef struct
{
  Level  levels[MAX_DEPTH];     // levels[depth - 1]
  bool   built[MAX_DEPTH];      // a level is built the first time it's entered
  Level *level;                 // the level the player is on
  Player player;
  int    depth;                 // 1 is the top level
  long   turn;                  // turns taken so far
} Game;

// Build a new level for `depth` (1 to MAX_DEPTH): 1 to MAX_ROOMS small
// rooms joined by corridors, with solid wall everywhere else and no
// monsters or items. The up staircase goes in the first room and the down
// staircase in the room furthest from it, except that the first level has
// no up staircase and the deepest has no down one. Uses rand(), so seed it
// with srand() first.
void level_init(Level *lv, int depth);

// Add the monsters and items for a newly built level: a few monsters,
// with common kinds more likely than rare ones, a few piles of crowns and, now and then,
// an amulet. Nothing is put on the stairs.
void level_populate(Level *lv);

// Put a stack of `count` items of the given kind on top of the pile at
// (x, y). Returns its index, or NONE if all item slots are in use.
int16_t item_spawn(Level *lv, uint8_t type, int count, int x, int y);

// Remove every pile of coins at (x, y) and return how many crowns they
// held (0 if none). Other items there stay.
int level_take_coins(Level *lv, int x, int y);

// Take the top item off the pile at (x, y): copy it to *out and free its
// slot. Returns false, changing nothing, if there is no item there.
bool level_take_item(Level *lv, int x, int y, Item *out);

// True if (x, y) is in bounds, not a wall, and has no monster on it.
// Does not check for the player.
bool level_can_enter(const Level *lv, int x, int y);

// "The " for a kind of monster ("The goblin"), "" for a named one whose
// name starts with a capital ("Helios"), for the start of a sentence.
const char *monster_the(const MonsterType *type);

// A random line from type's `lines`, or NULL if it can't talk.
const char *monster_random_line(const MonsterType *type);

// Put a new monster of the given kind on a random floor tile of a random
// room, never on the stairs or the up staircase's spot. Returns its index,
// or NONE if no free tile was found.
int16_t monster_spawn_in_room(Level *lv, uint8_t type);

// Put a new monster of the given kind at (x, y) with full HP.
// Returns its index, or NONE if (x, y) can't be entered or all slots are
// in use. Does not check for the player.
int16_t monster_spawn(Level *lv, uint8_t type, int x, int y);

// Caller must already have checked bounds and walkability,
// including whether the player or another monster is at (x, y).
void monster_move(Level *lv, int16_t id, int x, int y);

// Each living monster tries one step in a random direction (of 8).
// If that square is a wall, another monster or the player at (px, py),
// it stays put this turn. Uses rand(), so seed it with srand() first.
void monsters_wander(Level *lv, int px, int py);

// How far the player can see, in tiles.
#define FOV_RADIUS 8

// Recompute what can be seen from (px, py): clear every tile's `visible`,
// then set `visible` and `explored` on each tile within `radius` that has
// a clear line of sight. Walls block sight; doors and monsters don't.
// Symmetric: if one tile can see another, the reverse is also true.
void level_update_fov(Level *lv, int px, int py, int radius);

// Map files, in mapfile.c. Each returns false on failure, with a
// message for the player in err.

// Write lv's terrain to a text file at path.
bool map_save(const Level *lv, const char *path, char *err, size_t err_size);

// Read a map file into lv: its terrain and stairs, with no rooms, monsters
// or items, and nothing explored. On failure lv is left as it was.
bool map_load(Level *lv, const char *path, char *err, size_t err_size);

#endif
