#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The screen shows one screen-sized quarter of a level at a time (flip
// screen): VIEW_W by VIEW_H tiles. A level is 2 by 2 quarters.
#define VIEW_W       80
#define VIEW_H       21
#define MAP_W        (2 * VIEW_W)
#define MAP_H        (2 * VIEW_H)
#define MAX_MONSTERS 64
#define MAX_ITEMS    128
#define MAX_ROOMS    20
#define MAX_DEPTH    10   // levels in the dungeon
#define NONE         (-1)

typedef enum
{
  T_WALL,
  T_FLOOR,             // room floor
  T_CORRIDOR,
  T_DOOR,
  T_STAIRS_UP,
  T_STAIRS_DOWN,
  T_SHALLOW,           // shallow water: can rust iron
  T_DEEP               // deep water: rusts iron faster and drains health;
                       // only monsters that fly go in
} Terrain;

typedef struct
{
  uint8_t terrain;     // a Terrain value
  bool    explored;    // player has seen it before
  bool    visible;     // in view this turn
  int16_t monster;     // index into monsters[], or NONE
  int16_t first_item;  // head of this tile's item pile, or NONE
  bool    web;         // a spider's web: catches the player; see Player.stuck
} Tile;

typedef enum
{
  M_GOBLIN,
  M_HELIOS,            // a goblin called Helios, who can talk
  M_ORC,
  M_TROLL,
  M_GIANT_ANT,         // fast, and usually in a group
  M_KILLER_BEE,        // fast, in swarms, and its sting can poison
  M_ACID_BLOB,         // slow, and its acid can corrode weapons and armor
  M_WINTER_WOLF,       // fast and tough, and its icy breath does extra damage
  M_GAS_SPORE,         // slow and harmless, but explodes when killed
  M_BLUE_JELLY,        // never moves; hitting it chills you, and it divides
  M_MIMIC,             // looks like an item until the player steps into it
  M_ORC_SHAMAN,        // weak melee, but sometimes casts stun instead
  M_CAVE_SPIDER,       // weak, in groups, and spins webs where it goes
  M_YELLOW_LIGHT,      // glows; bursts next to the player, blinding them
  M_STALKER,           // invisible, but now and then noticed
  M_TITAN,             // strong and deep down; stuns and summons monsters
  M_RED_NAGA,          // breathes fire along a line from a distance
  M_SKELETON,          // may carry a weapon and armor; its touch slows
  M_DOPPELGANGER,      // looks like the player, and takes monsters' shapes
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

// Something extra a monster's hit can do, as well as its damage.
typedef enum
{
  AE_NONE,
  AE_POISON,           // poisons the player for a while; see Player.poison
  AE_ACID,             // corrodes the wielded weapon or the worn armor
  AE_COLD              // extra cold damage, 1 to COLD_DAMAGE
} AttackEffect;

// A spell a monster can cast at the player next to it, instead of an
// ordinary attack; for MonsterType.spells.
typedef enum
{
  SP_NONE,
  SP_STUN,             // stuns the player for a while; see Player.stun
  SP_SUMMON,           // brings 1 to 8 monsters around the player
  SP_SLOW              // a slowing touch; see Player.slow
} Spell;

// Most spells one kind of monster knows.
#define MAX_SPELLS 2

// A spell a monster knows, and the percent chance that it's cast instead
// of an attack.
typedef struct
{
  uint8_t spell;       // a Spell; SP_NONE for an unused slot
  int     chance;
} KnownSpell;

// Resistances, as bits for MonsterType.resists and Player.resists.
enum
{
  RESIST_COLD   = 1,
  RESIST_POISON = 2,
  RESIST_FIRE   = 4
};

// Stats shared by every monster of one kind.
typedef struct
{
  const char *name;
  char        glyph;
  int         max_hp;
  // Most damage one hit does; each hit does 1 to `damage`. 0 for a
  // monster that never attacks.
  int         damage;
  // How many times it acts (attacks or moves) each turn on average; the
  // player acts once. 1.5 acts once, then twice, and so on; 0.5 acts
  // every other turn. Halves and quarters add up exactly; tenths drift.
  float       speed;
  // Never attacks; walking into it tries to swap places instead of
  // attacking it.
  bool        peaceful;
  // Experience the player gets for killing one.
  int         xp;
  // An AttackEffect, and the percent chance that a hit has it.
  uint8_t     attack_effect;
  int         effect_chance;
  // Percent chance that it turns up on a new level in a group of
  // group_min to group_max of its kind, itself included; 0 for always
  // alone.
  int         group_chance;
  int         group_min;
  int         group_max;
  // Things it can say, ending with NULL; NULL if it can't talk.
  const char *const *lines;
  // A conversation tree for the c command, used instead of `lines`; NULL
  // if it has none.
  const DialogueNode *dialogue;
  // How often it turns up on new levels compared with other kinds; 0
  // for monsters placed by hand, like Helios.
  int         frequency;
  // Blows up when killed, hurting everything in the 3x3 square around it.
  bool        explodes;
  // An AttackEffect that hurts the player for attacking it in melee, such
  // as AE_COLD; AE_NONE for none.
  uint8_t     passive;
  // RESIST_ bits. Eating a tin of it may give the player one of them.
  uint8_t     resists;
  bool tinnable;
  // Turns up disguised as a random item, and keeps still until the
  // player tries to step onto it; see Monster.disguise.
  bool        mimics;
  // Spells it knows. Each attack rolls once for all of them, so their
  // chances add up: two spells at 10 each mean an 80% chance of an
  // ordinary attack. Spells always work.
  KnownSpell  spells[MAX_SPELLS];
  // The shallowest dungeon level it turns up on by itself; 0 for any.
  int         min_depth;
  // Sometimes leaves a web on the tile it moves off; see Tile.web.
  bool        spins_webs;
  // Lights the tiles up to this far from it (a square), so the player
  // sees them from anywhere in line of sight of it; 0 for no light.
  int         light_radius;
  // Its attack is a burst: it hits for 1 to `damage` without missing,
  // blinds the player for BURST_BLIND_DICE d20 turns, and destroys it.
  bool        bursts;
  // Can't be seen, except on turns the player notices it: a
  // NOTICE_CHANCE percent chance each turn, ATTACK_NOTICE_CHANCE on turns
  // it attacks. See Monster.noticed.
  bool        invisible;
  // From a distance, sometimes breathes fire at the player along a
  // straight line (across, down or diagonal), up to BREATH_RANGE tiles,
  // burning everything on the way.
  bool        fire_breath;
  // Turns up with a random weapon and armor now and then, uses them like
  // the player does, and drops them when killed; see Monster.weapon.
  bool        armed;
  // Now and then turns into another kind of monster, or back into itself;
  // see Monster.true_type.
  bool        shapeshifts;
  // Has no mind, so an amulet of ESP doesn't show it.
  bool        mindless;
  // Crosses deep water, which other monsters keep out of.
  bool        flies;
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
  float   energy;      // actions it has built up; it acts while it has 1
  // The ItemKind a mimic is drawn as while hidden, or NONE once it's
  // shown itself (and for every other monster). A hidden mimic doesn't
  // move or attack, and doesn't count as a hostile next to the player.
  int16_t disguise;
  // For an invisible kind: the player noticed it this turn, so it's shown
  // and named. Rolled again every turn.
  bool    noticed;
  bool    was_noticed; // noticed the turn before, so no new glimpse message
  bool    attacked;    // attacked the player this turn
  // The ItemKind of the weapon it wields and the armor it wears, or NONE.
  // The weapon's attack adds to its damage, the armor's defense makes the
  // player's attacks less likely to hit, and both drop when it dies.
  int16_t weapon;
  int16_t armor;
  // The MonsterKind it really is. Differs from `type` only for a
  // shapeshifter in another shape: it then looks, fights and resists like
  // `type`, but keeps its own hp, and gives its own kind's experience.
  uint8_t true_type;
} Monster;

// Every concrete item, in one flat list. Its class and subtype are in
// its item_types[] row.
typedef enum
{
  I_COIN,              // a pile of crowns
  I_FETISH_HEALTH,     // amulet: regenerates HP while worn
  I_AMULET_ESP,        // amulet: senses monsters' minds while worn
  I_AMULET_LIFE,       // amulet: saves its wearer from death, once
  I_IRON_DAGGER,       // weapon
  I_AXE,               // weapon
  I_LEATHER_ARMOR,     // armor
  I_STUDDED_ARMOR,     // armor
  I_FOOD_RATION,       // food
  I_TIN,               // food: a tin of some monster's meat; see Item.content
  I_COUNT              // number of item types; keep last
} ItemKind;

typedef enum
{
  IC_COIN,
  IC_AMULET,
  IC_WEAPON,
  IC_ARMOR,
  IC_FOOD
} ItemClass;

// Kinds of amulet, for ItemType.subtype.
typedef enum
{
  AM_NONE,             // not an amulet
  AM_FETISH,
  AM_AMULET
} AmuletKind;

// What an item does while worn.
typedef enum
{
  FX_NONE,
  FX_REGEN,            // 1 HP every `period` turns
  FX_ESP,              // shows monsters with minds; see player_senses
  FX_LIFE_SAVING       // undoes one death, then is gone; see player_dies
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
  // Weapons, while wielded: `attack` is added to the damage of each of
  // the player's hits, and each point of `defense` makes monsters' attacks
  // DEFENSE_STEP percent less likely to hit. Fractions count as a chance
  // of the next whole point: 3.5 adds 3 or 4 damage, equally often.
  // Armor, while worn: `defense` is its AC, and works the same way as a
  // weapon's; the two add up.
  float       attack;
  float       defense;
  // Food: turns of hunger one serving takes away.
  int         nutrition;
  // Made at least partly of iron, so water can rust it.
  bool        iron;
} ItemType;

extern const ItemType item_types[I_COUNT];

typedef struct
{
  bool    used;        // is this slot in use?
  uint8_t type;        // an ItemKind, index into item_types[]
  int     x;
  int     y;
  int     count;       // how many are in this stack, e.g. crowns in a pile
  int     corrosion;   // acid damage, 0 to MAX_CORROSION; see item_attack
  int     rust;        // water damage to iron, 0 to MAX_RUST; same effect
  int     content;     // I_TIN: the MonsterKind inside
  int16_t next;        // next item on the same tile, or NONE
} Item;

// Most times acid can corrode one item.
#define MAX_CORROSION 3

// Most times water can rust one item.
#define MAX_RUST 3

// An item's attack and defense after corrosion and rust: each level of
// either takes DAMAGE_STEP (in game.c) off both, though never below 0.
float item_attack(const Item *it);
float item_defense(const Item *it);

// What goes before the item's name for its corrosion, with a space after
// it, such as "very corroded "; "" if it has none.
const char *item_condition(const Item *it);

// The item's full name, with its condition and, for a tin, what's in it:
// "very corroded axe", "rusty iron dagger", "tin of blue jelly".
void item_name(const Item *it, char *buf, size_t size);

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
  int     poison;      // turns of poison left; 0 if not poisoned
  int     stun;        // turns of stun left; while stunned, moves go astray
  int     stuck;       // tries left to break out of a web; 0 if free
  int     blind;       // turns of blindness left; blind, the player sees
                       // only their own tile
  int     slow;        // turns of slowness left; slowed, monsters get two
                       // turns' worth of actions for each of the player's
  int16_t weapon;      // pack slot of the wielded weapon, or NONE
  int16_t armor;       // pack slot of the worn armor, or NONE
  int     nutrition;   // turns until hunger sets in further; see hunger_stage
  int     xp;          // experience from kills, in all
  int     level;       // experience level, from 1; see gain_xp
  uint8_t resists;     // RESIST_ bits, gained from tins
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

// Build a new level for `depth` (1 to MAX_DEPTH): up to MAX_ROOMS small
// rooms, each inside one screen-sized quarter of the map, joined by
// corridors, with solid wall everywhere else and no
// monsters or items. The up staircase goes in the first room and the down
// staircase in the room furthest from it, except that the first level has
// no up staircase and the deepest has no down one. Uses rand(), so seed it
// with srand() first.
void level_init(Level *lv, int depth);

// Add the monsters and items for a newly built level at `depth`: a few
// monsters, with common kinds more likely than rare ones and none that
// only turn up deeper (MonsterType.min_depth), a few piles of crowns and, now and then,
// an amulet. Nothing is put on the stairs.
void level_populate(Level *lv, int depth);

// Put a stack of `count` items of the given kind on top of the pile at
// (x, y). Returns its index, or NONE if all item slots are in use.
int16_t item_spawn(Level *lv, uint8_t type, int count, int x, int y);

// Put a tin of a random monster kind, picked like the level's monsters,
// at (x, y). Returns its index, or NONE if all item slots are in use.
int16_t tin_spawn(Level *lv, int x, int y);

// Remove every pile of coins at (x, y) and return how many crowns they
// held (0 if none). Other items there stay.
int level_take_coins(Level *lv, int x, int y);

// Take the top item off the pile at (x, y): copy it to *out and free its
// slot. Returns false, changing nothing, if there is no item there.
bool level_take_item(Level *lv, int x, int y, Item *out);
// Put a copy of *it, such as one from the player's pack, on top of the
// pile at (x, y), keeping its count, condition and contents. Returns its
// index, or NONE if the level has no room for another item.
int16_t level_put_item(Level *lv, const Item *it, int x, int y);

// True if (x, y) is in bounds, not a wall, and has no monster on it.
// Does not check for the player.
bool level_can_enter(const Level *lv, int x, int y);
// The same for a monster of the given kind, which also keeps out of deep
// water unless it flies.
bool monster_can_enter(const Level *lv, uint8_t type, int x, int y);
// True for shallow and deep water.
bool is_water(uint8_t terrain);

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

// Remove monster id from the level.
void monster_kill(Level *lv, int16_t id);

// Put a monster of the given kind on a free floor tile as close to (x, y)
// as there is one, at most a few tiles away; never on the stairs, the
// up staircase's spot, or (avoid_x, avoid_y), such as the player's tile
// (NONE, NONE for nothing). Returns its index, or NONE if there's no room.
int16_t monster_spawn_near(Level *lv, uint8_t type, int x, int y,
                           int avoid_x, int avoid_y);

// A random kind of monster that turns up on its own at `depth`, picked in
// proportion to frequency, worth at most max_xp experience, and other
// than not_kind (M_COUNT for none). Mimics are left out unless
// allow_mimics. Returns M_COUNT if no kind fits.
uint8_t monster_pick(int depth, int max_xp, uint8_t not_kind,
                     bool allow_mimics);

// True if monster id is hostile and on one of the 8 tiles around (px, py).
bool monster_next_to(const Level *lv, int16_t id, int px, int py);

// Start of a turn's monster actions: every living monster gains its
// speed in energy.
void monsters_gain_energy(Level *lv);

// True if monster id is alive and has the energy to act this round.
bool monster_can_act(const Level *lv, int16_t id);
// True if monster `id` is of an invisible kind and not noticed this turn.
bool monster_unseen(const Level *lv, int16_t id);
// Start of a turn: roll whether the player notices each invisible monster.
void monsters_roll_notice(Level *lv);

// True if any monster can still act this turn.
bool monsters_ready(const Level *lv);

// End of a round of monster actions: every monster that could act uses
// up 1 energy.
void monsters_spend_energy(Level *lv);

// One round of monster moves: each monster that can act tries one step
// in a random direction (of 8). If that square is a wall, another
// monster or the player at (px, py), it stays put this round. Hostile
// monsters next to the player stay put too, since they attack instead.
// Uses rand(), so seed it with srand() first.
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
