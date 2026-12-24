#include <game.h>

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const MonsterType monster_types[M_COUNT] = {
  [M_GOBLIN] = {
    .name = "goblin", .glyph = 'g', .max_hp = 5, .damage = 2, .speed = 1.0f,
    .xp = 2, .frequency = 6, .tinnable = false
  },
  [M_HELIOS] = {
    .name = "Helios", .glyph = 'g', .max_hp = 5, .speed = 1.0f, .peaceful = true,
    .lines = helios_lines, .dialogue = helios_talk, .tinnable = false
  },
  [M_ORC] = {
    .name = "orc", .glyph = 'o', .max_hp = 8, .damage = 3, .speed = 1.0f,
    .xp = 5, .frequency = 3, .tinnable = false
  },
  [M_TROLL] = {
    .name = "troll", .glyph = 'T', .max_hp = 15, .damage = 5, .speed = 1.0f,
    .xp = 15, .frequency = 1, .tinnable = false
  },
  [M_GIANT_ANT] = {
    .name = "giant ant", .glyph = 'a', .max_hp = 4, .damage = 2, .speed = 1.5f,
    .xp = 3, .frequency = 3, .group_chance = 75, .group_min = 2, .group_max = 3, .tinnable = true
  },
  [M_KILLER_BEE] = {
    .name = "killer bee", .glyph = 'b', .max_hp = 2, .damage = 1, .speed = 2.0f,
    .xp = 3, .frequency = 2, .attack_effect = AE_POISON, .effect_chance = 25,
    .resists = RESIST_POISON,
    .group_chance = 75, .group_min = 2, .group_max = 3, .tinnable = true,
    .flies = true
  },
  [M_ACID_BLOB] = {
    .name = "acid blob", .glyph = 'B', .max_hp = 6, .damage = 2, .speed = 0.5f,
    .xp = 4, .frequency = 3, .attack_effect = AE_ACID, .effect_chance = 50, .tinnable = true,
    .mindless = true
  },
  [M_WINTER_WOLF] = {
    .name = "winter wolf", .glyph = 'd', .max_hp = 12, .damage = 4,
    .speed = 1.25f, .xp = 12, .frequency = 1, .attack_effect = AE_COLD,
    .effect_chance = 33, .resists = RESIST_COLD, .tinnable = true
  },
  [M_GAS_SPORE] = {
    .name = "gas spore", .glyph = 'e', .max_hp = 3, .damage = 0, .speed = 0.5f,
    .xp = 3, .frequency = 2, .explodes = true, .tinnable = false,
    .mindless = true,
    .flies = true
  },
  [M_BLUE_JELLY] = {
    .name = "blue jelly", .glyph = 'j', .max_hp = 10, .damage = 0, .speed = 0.0f,
    .xp = 6, .frequency = 2, .passive = AE_COLD,
    .resists = RESIST_COLD | RESIST_POISON, .tinnable = true,
    .mindless = true
  },
  [M_MIMIC] = {
    .name = "mimic", .glyph = 'm', .max_hp = 15, .damage = 6, .speed = 0.5f,
    .xp = 12, .frequency = 1, .mimics = true, .tinnable = false,
    .mindless = true
  },
  [M_ORC_SHAMAN] = {
    .name = "orc shaman", .glyph = 'o', .max_hp = 6, .damage = 2,
    .speed = 1.0f, .xp = 8, .frequency = 2,
    .spells = { { SP_STUN, 10 } }, .tinnable = false
  },
  [M_CAVE_SPIDER] = {
    .name = "cave spider", .glyph = 's', .max_hp = 2, .damage = 1,
    .speed = 1.0f, .xp = 2, .frequency = 3, .group_chance = 75,
    .group_min = 2, .group_max = 4, .resists = RESIST_POISON,
    .spins_webs = true, .tinnable = true
  },
  [M_YELLOW_LIGHT] = {
    .name = "yellow light", .glyph = 'y', .max_hp = 3, .damage = 4,
    .speed = 1.25f, .xp = 4, .frequency = 1, .light_radius = 2,
    .bursts = true, .tinnable = false,
    .mindless = true,
    .flies = true
  },
  [M_STALKER] = {
    .name = "stalker", .glyph = 'E', .max_hp = 20, .damage = 4,
    .speed = 1.0f, .xp = 20, .frequency = 1, .invisible = true,
    .tinnable = false
  },
  [M_TITAN] = {
    .name = "titan", .glyph = 'H', .max_hp = 50, .damage = 8,
    .speed = 1.0f, .xp = 60, .frequency = 1, .min_depth = 6,
    .spells = { { SP_STUN, 10 }, { SP_SUMMON, 10 } }, .tinnable = false
  },
  [M_RED_NAGA] = {
    .name = "red naga", .glyph = 'N', .max_hp = 18, .damage = 4,
    .speed = 1.0f, .xp = 18, .frequency = 1, .min_depth = 3,
    .fire_breath = true, .resists = RESIST_FIRE | RESIST_POISON,
    .tinnable = true
  },
  [M_SKELETON] = {
    .name = "skeleton", .glyph = 'Z', .max_hp = 14, .damage = 3,
    .speed = 0.75f, .xp = 12, .frequency = 2, .min_depth = 2,
    .armed = true, .spells = { { SP_SLOW, 15 } },
    .resists = RESIST_COLD | RESIST_POISON, .tinnable = false,
    .mindless = true
  },
  [M_DOPPELGANGER] = {
    .name = "doppelganger", .glyph = '@', .max_hp = 20, .damage = 5,
    .speed = 1.0f, .xp = 20, .frequency = 1, .min_depth = 3,
    .shapeshifts = true, .tinnable = false
  },
};

// Monsters placed on each new level, which is four screens big.
#define MONSTERS_MIN 3
#define MONSTERS_MAX 8

// How often kind i comes up in monster_pick: its frequency, or 0 if it
// doesn't fit.
static int pick_weight(int i, int depth, int max_xp, uint8_t not_kind,
                       bool allow_mimics)
{
  const MonsterType *t = &monster_types[i];

  if (i == not_kind || t->min_depth > depth || t->xp > max_xp ||
      (t->mimics && !allow_mimics))
    return 0;

  return t->frequency;
}

uint8_t monster_pick(int depth, int max_xp, uint8_t not_kind,
                     bool allow_mimics)
{
  int total = 0;

  for (int i = 0; i < M_COUNT; i++)
    total += pick_weight(i, depth, max_xp, not_kind, allow_mimics);

  if (total == 0)
    return M_COUNT;

  int roll = rand() % total;

  for (int i = 0; i < M_COUNT; i++)
  {
    roll -= pick_weight(i, depth, max_xp, not_kind, allow_mimics);

    if (roll < 0)
      return i;
  }

  return M_COUNT;   // not reached
}

// A random monster kind for a new level at `depth`.
static uint8_t random_monster_kind(int depth)
{
  return monster_pick(depth, INT_MAX, M_COUNT, true);
}

static uint8_t random_tinnable_monster(void) {
  for (int n=0; n<10; n++) {
      uint8_t i = random_monster_kind(MAX_DEPTH);
      if (monster_types[i].tinnable)
          return i;
  }
  return M_GIANT_ANT;
}

// Random spots tried when placing a monster before giving up.
#define SPAWN_TRIES 20

const ItemType item_types[I_COUNT] = {
  [I_COIN] = {
    .name = "crown", .glyph = '$', .item_class = IC_COIN,
    .subtype = AM_NONE, .effect = FX_NONE
  },
  [I_FETISH_HEALTH] = {
    .name = "fetish of health", .glyph = '"', .item_class = IC_AMULET,
    .subtype = AM_FETISH, .effect = FX_REGEN, .period = 10
  },
  [I_AMULET_ESP] = {
    .name = "amulet of ESP", .glyph = '"', .item_class = IC_AMULET,
    .subtype = AM_AMULET, .effect = FX_ESP
  },
  [I_AMULET_LIFE] = {
    .name = "amulet of life saving", .glyph = '"', .item_class = IC_AMULET,
    .subtype = AM_AMULET, .effect = FX_LIFE_SAVING
  },
  [I_IRON_DAGGER] = {
    .name = "iron dagger", .glyph = ')', .item_class = IC_WEAPON,
    .subtype = AM_NONE, .effect = FX_NONE, .attack = 2.0f, .defense = 2.0f, .iron = true
  },
  [I_AXE] = {
    .name = "axe", .glyph = ')', .item_class = IC_WEAPON,
    .subtype = AM_NONE, .effect = FX_NONE, .attack = 3.5f, .defense = 1.5f, .iron = true
  },
  [I_LEATHER_ARMOR] = {
    .name = "leather armor", .glyph = '[', .item_class = IC_ARMOR,
    .subtype = AM_NONE, .effect = FX_NONE, .defense = 2.0f
  },
  [I_STUDDED_ARMOR] = {
    .name = "studded leather armor", .glyph = '[', .item_class = IC_ARMOR,
    .subtype = AM_NONE, .effect = FX_NONE, .defense = 3.0f, .iron = true
  },
  [I_FOOD_RATION] = {
    .name = "food ration", .glyph = '%', .item_class = IC_FOOD,
    .subtype = AM_NONE, .effect = FX_NONE, .nutrition = 800
  },
  [I_TIN] = {
    .name = "tin", .glyph = '%', .item_class = IC_FOOD,
    .subtype = AM_NONE, .effect = FX_NONE, .nutrition = 100
  },
};

// What each level of corrosion or rust takes off an item's attack and
// defense.
#define DAMAGE_STEP 0.5f

static float worn_down(float value, const Item *it)
{
  value -= (it->corrosion + it->rust) * DAMAGE_STEP;
  return value > 0.0f ? value : 0.0f;
}

float item_attack(const Item *it)
{
  return worn_down(item_types[it->type].attack, it);
}

float item_defense(const Item *it)
{
  return worn_down(item_types[it->type].defense, it);
}

const char *item_condition(const Item *it)
{
  static const char *const conditions[MAX_CORROSION + 1] = {
    "", "corroded ", "very corroded ", "thoroughly corroded "
  };

  return conditions[it->corrosion];
}

void item_name(const Item *it, char *buf, size_t size)
{
  static const char *const rust[MAX_RUST + 1] = {
    "", "rusty ", "very rusty ", "thoroughly rusty "
  };
  int len = snprintf(buf, size, "%s%s%s", rust[it->rust],
                     item_condition(it), item_types[it->type].name);

  if (it->type == I_TIN && len >= 0 && (size_t)len < size)
    snprintf(buf + len, size - len, " of %s", monster_types[it->content].name);
}

// A random item kind of the given ItemClass, each kind equally likely.
static uint8_t random_item_of_class(uint8_t item_class)
{
  uint8_t kinds[I_COUNT];
  int n = 0;

  for (int i = 0; i < I_COUNT; i++)
    if (item_types[i].item_class == item_class)
      kinds[n++] = i;

  return kinds[rand() % n];
}

// One level in this many gets an amulet, a weapon, armor, a food ration,
// or a tin; each is rolled separately.
#define AMULET_CHANCE 4
#define WEAPON_CHANCE 3
#define ARMOR_CHANCE  3
#define FOOD_CHANCE   1
#define TIN_CHANCE    2

// Piles of crowns per level, and the most crowns in one pile.
#define COIN_PILES_MIN 0
#define COIN_PILES_MAX 2
#define COIN_PILE_MAX  5

// Room floor sizes, not counting walls.
#define ROOM_MIN_W 4
#define ROOM_MAX_W 10
#define ROOM_MIN_H 3
#define ROOM_MAX_H 6

// Narrowest room that can have rounded corners. Doors keep 2 tiles clear
// of a rounded corner, so with both top (or both bottom) corners rounded a
// wall needs 5 tiles for one door spot.
#define ROUNDED_MIN_W 5

// Fewest tiles between two rooms' floors on one axis: their two walls and
// a one-tile lane for a corridor.
#define ROOM_GAP 3

// Fewest rooms a level tries for; a level is four screens big, so fewer
// would leave whole screens empty.
#define ROOMS_MIN 8

// Random placements tried per wanted room before giving up on it.
#define ROOM_TRIES 50

// Whole levels tried before falling back to a single room, which always
// works. Each try rerolls the room count and placement.
#define LEVEL_TRIES 200

// Most corridors added once every room can be reached, so that a level has
// loops and not just one way between rooms.
#define EXTRA_CORRIDORS 4

// Upper bound on doors a room can offer: one per wall tile along its four
// sides (fewer in practice, since spots next to corners are skipped).
#define MAX_DOORS (2 * (ROOM_MAX_W + ROOM_MAX_H))

#define TILE_COUNT (MAP_W * MAP_H)
#define TILE_INDEX(x, y) ((y) * MAP_W + (x))

// A random number from lo to hi, including both.
static int rand_range(int lo, int hi)
{
  return lo + rand() % (hi - lo + 1);
}

// True if a and b are closer than ROOM_GAP on both axes, which leaves no
// room for walls and a corridor lane between them.
static bool rooms_too_close(const Room *a, const Room *b)
{
  return a->x < b->x + b->w + ROOM_GAP && b->x < a->x + a->w + ROOM_GAP &&
         a->y < b->y + b->h + ROOM_GAP && b->y < a->y + a->h + ROOM_GAP;
}

static void carve_room(Level *lv, const Room *r)
{
  int last_x = r->x + r->w - 1;
  int last_y = r->y + r->h - 1;

  for (int y = r->y; y <= last_y; y++)
    for (int x = r->x; x <= last_x; x++)
      lv->tiles[y][x].terrain = T_FLOOR;

  // Put rock back in the rounded corners.
  if (r->rounded & CORNER_TOP_LEFT)     lv->tiles[r->y][r->x].terrain = T_WALL;
  if (r->rounded & CORNER_TOP_RIGHT)    lv->tiles[r->y][last_x].terrain = T_WALL;
  if (r->rounded & CORNER_BOTTOM_LEFT)  lv->tiles[last_y][r->x].terrain = T_WALL;
  if (r->rounded & CORNER_BOTTOM_RIGHT) lv->tiles[last_y][last_x].terrain = T_WALL;
}

// Inside the map's outer wall.
static bool in_inner_map(int x, int y)
{
  return x > 0 && x < MAP_W - 1 && y > 0 && y < MAP_H - 1;
}

// True if (x, y) or any of its 8 neighbours is corridor or door.
static bool near_passage(const Level *lv, int x, int y)
{
  for (int dy = -1; dy <= 1; dy++)
  {
    for (int dx = -1; dx <= 1; dx++)
    {
      int nx = x + dx;
      int ny = y + dy;

      if (nx < 0 || nx >= MAP_W || ny < 0 || ny >= MAP_H)
        continue;

      uint8_t t = lv->tiles[ny][nx].terrain;

      if (t == T_CORRIDOR || t == T_DOOR)
        return true;
    }
  }

  return false;
}


// Mark the tiles a new corridor may use: rock inside the outer wall, away
// from every room and not touching any existing corridor or door.
static void find_open_tiles(const Level *lv, bool open[MAP_H][MAP_W])
{
  // Mark every room's floor and walls first, rather than checking each
  // tile against every room.
  static bool room_area[MAP_H][MAP_W];

  memset(room_area, 0, sizeof room_area);

  for (int i = 0; i < lv->room_count; i++)
  {
    const Room *r = &lv->rooms[i];

    for (int y = r->y - 1; y <= r->y + r->h; y++)
      for (int x = r->x - 1; x <= r->x + r->w; x++)
        room_area[y][x] = true;
  }

  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      open[y][x] = in_inner_map(x, y) &&
                   !room_area[y][x] &&
                   !near_passage(lv, x, y);
}

// Add a door candidate if the door doesn't touch an existing passage and
// the tile just outside it is open. Returns the new candidate count.
static int add_door(const Level *lv, const bool open[MAP_H][MAP_W],
                    int door_x, int door_y, int exit_x, int exit_y,
                    int doors[], int exits[], int n)
{
  if (exit_x < 0 || exit_x >= MAP_W || exit_y < 0 || exit_y >= MAP_H)
    return n;

  if (!open[exit_y][exit_x] || near_passage(lv, door_x, door_y))
    return n;

  doors[n] = TILE_INDEX(door_x, door_y);
  exits[n] = TILE_INDEX(exit_x, exit_y);
  return n + 1;
}

// Floor positions to skip at one end of a wall so a door isn't on or
// beside the corner there: 1 for a square corner, 2 for a rounded one,
// whose corner piece sits one tile further in along the wall.
static int corner_margin(const Room *r, int corner)
{
  return (r->rounded & corner) ? 2 : 1;
}

// List every usable door on r's walls, with the tile just outside each
// one. Doors are never on a corner or on the wall tile next to one, so
// each wall skips corner_margin() positions at each end. Returns how many
// there are; a short side wall with rounded corners may have no spots.
static int find_doors(const Level *lv, const bool open[MAP_H][MAP_W],
                      const Room *r, int doors[], int exits[])
{
  int n = 0;
  int top = r->y - 1;
  int bottom = r->y + r->h;
  int left = r->x - 1;
  int right = r->x + r->w;
  int end_x = r->x + r->w;
  int end_y = r->y + r->h;

  for (int x = r->x + corner_margin(r, CORNER_TOP_LEFT);
       x < end_x - corner_margin(r, CORNER_TOP_RIGHT); x++)
    n = add_door(lv, open, x, top, x, top - 1, doors, exits, n);

  for (int x = r->x + corner_margin(r, CORNER_BOTTOM_LEFT);
       x < end_x - corner_margin(r, CORNER_BOTTOM_RIGHT); x++)
    n = add_door(lv, open, x, bottom, x, bottom + 1, doors, exits, n);

  for (int y = r->y + corner_margin(r, CORNER_TOP_LEFT);
       y < end_y - corner_margin(r, CORNER_BOTTOM_LEFT); y++)
    n = add_door(lv, open, left, y, left - 1, y, doors, exits, n);

  for (int y = r->y + corner_margin(r, CORNER_TOP_RIGHT);
       y < end_y - corner_margin(r, CORNER_BOTTOM_RIGHT); y++)
    n = add_door(lv, open, right, y, right + 1, y, doors, exits, n);

  return n;
}

// Dig the shortest corridor from any door of a to any door of b, using
// only open tiles, so it never crosses or touches a room or another
// corridor. Both ends get a T_DOOR. Returns false, changing nothing, if
// there is no such path.
static bool connect_rooms(Level *lv, const Room *a, const Room *b)
{
  // The arrays here are static because together they're too big to put
  // on the stack comfortably: several times the size of the map.
  static bool open[MAP_H][MAP_W];
  find_open_tiles(lv, open);

  int a_doors[MAX_DOORS], a_exits[MAX_DOORS];
  int b_doors[MAX_DOORS], b_exits[MAX_DOORS];
  int na = find_doors(lv, open, a, a_doors, a_exits);
  int nb = find_doors(lv, open, b, b_doors, b_exits);

  // For each exit tile, the door it belongs to, or NONE.
  static int a_door_at[TILE_COUNT], b_door_at[TILE_COUNT];
  // Tile each tile was reached from: NONE for a start tile, UNSEEN if the
  // search hasn't got there.
  enum { UNSEEN = -2 };
  static int came_from[TILE_COUNT];

  for (int i = 0; i < TILE_COUNT; i++)
  {
    a_door_at[i] = NONE;
    b_door_at[i] = NONE;
    came_from[i] = UNSEEN;
  }

  for (int i = 0; i < nb; i++)
    b_door_at[b_exits[i]] = b_doors[i];

  // Breadth-first search starting from all of a's exits at once, so the
  // first of b's exits it reaches gives the shortest corridor overall.
  static int queue[TILE_COUNT];
  int head = 0, tail = 0;

  for (int i = 0; i < na; i++)
  {
    if (came_from[a_exits[i]] == UNSEEN)
    {
      a_door_at[a_exits[i]] = a_doors[i];
      came_from[a_exits[i]] = NONE;
      queue[tail++] = a_exits[i];
    }
  }

  static const int dx[4] = { 0, 0, -1, 1 };
  static const int dy[4] = { -1, 1, 0, 0 };
  int end = NONE;

  while (head < tail && end == NONE)
  {
    int cur = queue[head++];

    if (b_door_at[cur] != NONE)
    {
      end = cur;
      break;
    }

    int cx = cur % MAP_W;
    int cy = cur / MAP_W;

    for (int d = 0; d < 4; d++)
    {
      int nx = cx + dx[d];
      int ny = cy + dy[d];
      int next = TILE_INDEX(nx, ny);

      if (open[ny][nx] && came_from[next] == UNSEEN)
      {
        came_from[next] = cur;
        queue[tail++] = next;
      }
    }
  }

  if (end == NONE)
    return false;

  int b_door = b_door_at[end];
  int tile = end;

  while (came_from[tile] != NONE)
  {
    lv->tiles[tile / MAP_W][tile % MAP_W].terrain = T_CORRIDOR;
    tile = came_from[tile];
  }

  // tile is now the start: one of a's exits.
  int a_door = a_door_at[tile];
  lv->tiles[tile / MAP_W][tile % MAP_W].terrain = T_CORRIDOR;
  lv->tiles[a_door / MAP_W][a_door % MAP_W].terrain = T_DOOR;
  lv->tiles[b_door / MAP_W][b_door % MAP_W].terrain = T_DOOR;
  return true;
}

// Join all rooms into one network, trying the closest pairs first
// (Kruskal's algorithm). A pair is skipped if its rooms are already
// connected, or if no corridor fits; a later, longer pair may then join
// them instead. Then add up to EXTRA_CORRIDORS more, again closest first,
// between rooms with no corridor of their own yet. Returns true if every
// room ended up connected.
static bool connect_all_rooms(Level *lv)
{
  int n = lv->room_count;

  typedef struct { int a, b, dist; bool joined; } Pair;
  Pair pairs[MAX_ROOMS * (MAX_ROOMS - 1) / 2];
  int pair_count = 0;

  for (int i = 0; i < n; i++)
  {
    for (int j = i + 1; j < n; j++)
    {
      const Room *a = &lv->rooms[i];
      const Room *b = &lv->rooms[j];
      int ddx = (a->x + a->w / 2) - (b->x + b->w / 2);
      int ddy = (a->y + a->h / 2) - (b->y + b->h / 2);
      Pair p = { i, j, abs(ddx) + abs(ddy), false };

      // Insertion sort, shortest distance first.
      int k = pair_count++;

      while (k > 0 && pairs[k - 1].dist > p.dist)
      {
        pairs[k] = pairs[k - 1];
        k--;
      }

      pairs[k] = p;
    }
  }

  // group[i] is the network room i belongs to.
  int group[MAX_ROOMS];
  int groups = n;

  for (int i = 0; i < n; i++)
    group[i] = i;

  for (int i = 0; i < pair_count && groups > 1; i++)
  {
    int ga = group[pairs[i].a];
    int gb = group[pairs[i].b];

    if (ga == gb)
      continue;

    if (!connect_rooms(lv, &lv->rooms[pairs[i].a], &lv->rooms[pairs[i].b]))
      continue;

    pairs[i].joined = true;

    for (int r = 0; r < n; r++)
      if (group[r] == gb)
        group[r] = ga;

    groups--;
  }

  if (groups > 1)
    return false;

  int extra = 0;

  for (int i = 0; i < pair_count && extra < EXTRA_CORRIDORS; i++)
  {
    if (!pairs[i].joined &&
        connect_rooms(lv, &lv->rooms[pairs[i].a], &lv->rooms[pairs[i].b]))
      extra++;
  }

  return true;
}

// Fill the map with wall and place up to `wanted` rooms. Rooms stay
// inside the outer wall, so the map edge is always wall. The first room
// always fits, so there is at least one.
static void place_rooms(Level *lv, int wanted)
{
  for (int y = 0; y < MAP_H; y++)
  {
    for (int x = 0; x < MAP_W; x++)
    {
      lv->tiles[y][x] = (Tile){
        .terrain = T_WALL,
        .monster = NONE,
        .first_item = NONE
      };
    }
  }

  lv->room_count = 0;

  for (int tries = 0;
       lv->room_count < wanted && tries < wanted * ROOM_TRIES;
       tries++)
  {
    Room r;
    r.w = rand_range(ROOM_MIN_W, ROOM_MAX_W);
    r.h = rand_range(ROOM_MIN_H, ROOM_MAX_H);

    // Keep the room, walls included, inside one screen-sized quarter of
    // the map, so the flip-screen view never cuts a room in half.
    int quarter_x = rand_range(0, MAP_W / VIEW_W - 1) * VIEW_W;
    int quarter_y = rand_range(0, MAP_H / VIEW_H - 1) * VIEW_H;

    r.x = rand_range(quarter_x + 1, quarter_x + VIEW_W - 1 - r.w);
    r.y = rand_range(quarter_y + 1, quarter_y + VIEW_H - 1 - r.h);

    // Rooms at least ROUNDED_MIN_W wide, so the top and bottom walls keep
    // a door spot, can have rounded corners. About half of them are fully
    // rounded; in the rest, each corner is rounded with a 50% chance.
    r.rounded = 0;

    if (r.w >= ROUNDED_MIN_W)
    {
      if (rand() % 2)
        r.rounded = CORNER_ALL;
      else
        for (int c = 0; c < 4; c++)
          if (rand() % 2)
            r.rounded |= 1 << c;
    }

    bool fits = true;

    for (int i = 0; i < lv->room_count && fits; i++)
      fits = !rooms_too_close(&r, &lv->rooms[i]);

    if (!fits)
      continue;

    carve_room(lv, &r);
    lv->rooms[lv->room_count++] = r;
  }
}

// True if any of the 8 neighbours of (x, y) is a door.
static bool next_to_door(const Level *lv, int x, int y)
{
  for (int dy = -1; dy <= 1; dy++)
    for (int dx = -1; dx <= 1; dx++)
      if (lv->tiles[y + dy][x + dx].terrain == T_DOOR)
        return true;

  return false;
}

// Tries at a random spot that isn't next to a door before taking any one.
#define SPOT_TRIES 100

// Pick a floor tile in r other than (avoid_x, avoid_y), preferring one not
// next to a door so nothing placed there can block a doorway. Rooms are
// far smaller than the map edge, so the neighbour checks stay in bounds.
static void random_room_tile(const Level *lv, const Room *r,
                             int avoid_x, int avoid_y, int *out_x, int *out_y)
{
  for (int tries = 0; tries < SPOT_TRIES; tries++)
  {
    int x = rand_range(r->x, r->x + r->w - 1);
    int y = rand_range(r->y, r->y + r->h - 1);

    if (lv->tiles[y][x].terrain == T_FLOOR && (x != avoid_x || y != avoid_y) &&
        !next_to_door(lv, x, y))
    {
      *out_x = x;
      *out_y = y;
      return;
    }
  }

  // Every room has more than one floor tile, so this always finds one.
  for (int y = r->y; y < r->y + r->h; y++)
  {
    for (int x = r->x; x < r->x + r->w; x++)
    {
      if (lv->tiles[y][x].terrain == T_FLOOR && (x != avoid_x || y != avoid_y))
      {
        *out_x = x;
        *out_y = y;
        return;
      }
    }
  }
}

// The room whose centre is furthest from rooms[0]'s, or rooms[0] itself
// if it's the only one.
static const Room *furthest_room(const Level *lv)
{
  const Room *first = &lv->rooms[0];
  const Room *best = first;
  int best_dist = -1;

  for (int i = 1; i < lv->room_count; i++)
  {
    const Room *r = &lv->rooms[i];
    int dist = abs((r->x + r->w / 2) - (first->x + first->w / 2)) +
               abs((r->y + r->h / 2) - (first->y + first->h / 2));

    if (dist > best_dist)
    {
      best = r;
      best_dist = dist;
    }
  }

  return best;
}

// Up staircase (or start spot) in the first room, down staircase in the
// room furthest from it, so the player has to cross the level.
static void place_stairs(Level *lv, int depth)
{
  random_room_tile(lv, &lv->rooms[0], NONE, NONE, &lv->up_x, &lv->up_y);

  if (depth > 1)
    lv->tiles[lv->up_y][lv->up_x].terrain = T_STAIRS_UP;

  lv->down_x = NONE;
  lv->down_y = NONE;

  if (depth < MAX_DEPTH)
  {
    random_room_tile(lv, furthest_room(lv), lv->up_x, lv->up_y,
                     &lv->down_x, &lv->down_y);
    lv->tiles[lv->down_y][lv->down_x].terrain = T_STAIRS_DOWN;
  }
}

// One room in this many, of those big enough, has a pool.
#define POOL_CHANCE 4

// Smallest room that can have one.
#define POOL_ROOM_MIN_W 5
#define POOL_ROOM_MIN_H 4

// Fill the middle of a room with water, leaving a ring of floor along its
// walls, so every door can be reached dry. Corners are left out at random
// to vary the shape, and stairs and the start spot stay dry. Water with
// water on all four sides is deep.
static void place_pool(Level *lv, const Room *r)
{
  int left = r->x + 1, right = r->x + r->w - 2;
  int top = r->y + 1, bottom = r->y + r->h - 2;

  for (int y = top; y <= bottom; y++)
  {
    for (int x = left; x <= right; x++)
    {
      bool corner = (x == left || x == right) && (y == top || y == bottom);

      if (lv->tiles[y][x].terrain == T_FLOOR &&
          (x != lv->up_x || y != lv->up_y) && !(corner && rand() % 2 == 0))
        lv->tiles[y][x].terrain = T_SHALLOW;
    }
  }

  for (int y = top; y <= bottom; y++)
    for (int x = left; x <= right; x++)
      if (is_water(lv->tiles[y][x].terrain) &&
          is_water(lv->tiles[y - 1][x].terrain) &&
          is_water(lv->tiles[y + 1][x].terrain) &&
          is_water(lv->tiles[y][x - 1].terrain) &&
          is_water(lv->tiles[y][x + 1].terrain))
        lv->tiles[y][x].terrain = T_DEEP;
}

static void place_pools(Level *lv)
{
  for (int i = 0; i < lv->room_count; i++)
  {
    const Room *r = &lv->rooms[i];

    if (r->w >= POOL_ROOM_MIN_W && r->h >= POOL_ROOM_MIN_H &&
        rand() % POOL_CHANCE == 0)
      place_pool(lv, r);
  }
}

void level_init(Level *lv, int depth)
{
  // If the rooms can't all be joined, throw the layout away and try a new
  // one. A single room needs no corridors, so the last resort always works.
  for (int attempt = 0; ; attempt++)
  {
    int wanted = attempt < LEVEL_TRIES ? rand_range(ROOMS_MIN, MAX_ROOMS) : 1;

    place_rooms(lv, wanted);

    if (connect_all_rooms(lv))
      break;
  }

  place_stairs(lv, depth);
  place_pools(lv);

  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    lv->monsters[i] = (Monster){ .alive = false };
  }

  for (int i = 0; i < MAX_ITEMS; i++)
  {
    lv->items[i] = (Item){ .used = false, .next = NONE };
  }
}

// How far from (x, y) monster_spawn_near may place a monster, in tiles.
#define GROUP_SPREAD 3

int16_t monster_spawn_near(Level *lv, uint8_t type, int x, int y,
                           int avoid_x, int avoid_y)
{
  // Try each ring of tiles around (x, y) in turn, nearest first, picking
  // a random free tile in the first ring that has one.
  for (int dist = 1; dist <= GROUP_SPREAD; dist++)
  {
    int free_x[8 * GROUP_SPREAD], free_y[8 * GROUP_SPREAD];
    int n = 0;

    for (int ty = y - dist; ty <= y + dist; ty++)
    {
      for (int tx = x - dist; tx <= x + dist; tx++)
      {
        bool on_ring = abs(tx - x) == dist || abs(ty - y) == dist;

        if (on_ring && level_can_enter(lv, tx, ty) &&
            lv->tiles[ty][tx].terrain == T_FLOOR &&
            (tx != lv->up_x || ty != lv->up_y) &&
            (tx != avoid_x || ty != avoid_y))
        {
          free_x[n] = tx;
          free_y[n] = ty;
          n++;
        }
      }
    }

    if (n > 0)
    {
      int pick = rand_range(0, n - 1);

      return monster_spawn(lv, type, free_x[pick], free_y[pick]);
    }
  }

  return NONE;
}

// One pick of a new level's monsters: a monster of a random kind in a
// random room, sometimes with others of its kind around it.
static void spawn_monster_or_group(Level *lv, int depth)
{
  uint8_t kind = random_monster_kind(depth);
  const MonsterType *type = &monster_types[kind];
  int16_t first = monster_spawn_in_room(lv, kind);

  if (first == NONE || rand_range(1, 100) > type->group_chance)
    return;

  int size = rand_range(type->group_min, type->group_max);
  const Monster *m = &lv->monsters[first];

  for (int i = 1; i < size; i++)
    monster_spawn_near(lv, kind, m->x, m->y, NONE, NONE);
}

// A random spot for an item: plain floor in a random room.
static void random_item_spot(Level *lv, int *x, int *y)
{
  const Room *r = &lv->rooms[rand_range(0, lv->room_count - 1)];

  random_room_tile(lv, r, lv->up_x, lv->up_y, x, y);
}

// One time in `chance`, put a random item of the given ItemClass in a
// random room.
static void maybe_spawn_item(Level *lv, uint8_t item_class, int chance)
{
  if (rand() % chance != 0)
    return;

  int x, y;

  random_item_spot(lv, &x, &y);
  item_spawn(lv, random_item_of_class(item_class), 1, x, y);
}

int16_t tin_spawn(Level *lv, int x, int y)
{
  int16_t id = item_spawn(lv, I_TIN, 1, x, y);

  if (id != NONE)
    lv->items[id].content = random_tinnable_monster();

  return id;
}

void level_populate(Level *lv, int depth)
{
  int x, y;
  // A group counts as one, so levels with groups have more monsters.
  int monsters = rand_range(MONSTERS_MIN, MONSTERS_MAX);

  for (int i = 0; i < monsters; i++)
    spawn_monster_or_group(lv, depth);

  // random_room_tile only picks plain floor, so coins never land on the
  // stairs; avoiding up_x/up_y also keeps them off level 1's start spot.
  int piles = rand_range(COIN_PILES_MIN, COIN_PILES_MAX);

  for (int i = 0; i < piles; i++)
  {
    const Room *r = &lv->rooms[rand_range(0, lv->room_count - 1)];

    random_room_tile(lv, r, lv->up_x, lv->up_y, &x, &y);
    item_spawn(lv, I_COIN, rand_range(1, COIN_PILE_MAX), x, y);
  }

  maybe_spawn_item(lv, IC_AMULET, AMULET_CHANCE);
  maybe_spawn_item(lv, IC_WEAPON, WEAPON_CHANCE);
  maybe_spawn_item(lv, IC_ARMOR, ARMOR_CHANCE);

  // Rations and tins are both food, so they're placed by kind rather than
  // by class.
  if (rand() % FOOD_CHANCE == 0)
  {
    random_item_spot(lv, &x, &y);
    item_spawn(lv, I_FOOD_RATION, 1, x, y);
  }

  if (rand() % TIN_CHANCE == 0)
  {
    random_item_spot(lv, &x, &y);
    tin_spawn(lv, x, y);
  }
}

int16_t item_spawn(Level *lv, uint8_t type, int count, int x, int y)
{
  for (int16_t i = 0; i < MAX_ITEMS; i++)
  {
    if (!lv->items[i].used)
    {
      lv->items[i] = (Item){
        .used = true,
        .type = type,
        .x = x,
        .y = y,
        .count = count,
        .next = lv->tiles[y][x].first_item
      };
      lv->tiles[y][x].first_item = i;
      return i;
    }
  }

  return NONE;
}

int16_t level_put_item(Level *lv, const Item *it, int x, int y)
{
  int16_t id = item_spawn(lv, it->type, it->count, x, y);

  if (id != NONE)
  {
    lv->items[id].corrosion = it->corrosion;
    lv->items[id].rust = it->rust;
    lv->items[id].content = it->content;
  }

  return id;
}

int level_take_coins(Level *lv, int x, int y)
{
  int total = 0;
  // Points at the link to the current item, so it can be cut out of the
  // pile without special-casing the first one.
  int16_t *link = &lv->tiles[y][x].first_item;

  while (*link != NONE)
  {
    Item *it = &lv->items[*link];

    if (it->type == I_COIN)
    {
      total += it->count;
      it->used = false;
      *link = it->next;
    }
    else
    {
      link = &it->next;
    }
  }

  return total;
}

bool level_take_item(Level *lv, int x, int y, Item *out)
{
  int16_t id = lv->tiles[y][x].first_item;

  if (id == NONE)
    return false;

  Item *it = &lv->items[id];

  *out = *it;
  out->next = NONE;
  lv->tiles[y][x].first_item = it->next;
  it->used = false;
  return true;
}

bool level_can_enter(const Level *lv, int x, int y)
{
  if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
    return false;

  const Tile *t = &lv->tiles[y][x];
  return t->terrain != T_WALL && t->monster == NONE;
}

bool is_water(uint8_t terrain)
{
  return terrain == T_SHALLOW || terrain == T_DEEP;
}

bool monster_can_enter(const Level *lv, uint8_t type, int x, int y)
{
  return level_can_enter(lv, x, y) &&
         (lv->tiles[y][x].terrain != T_DEEP || monster_types[type].flies);
}

int16_t monster_spawn_in_room(Level *lv, uint8_t type)
{
  // random_room_tile only picks plain floor, but the tile may already
  // hold a monster, so try a few spots.
  for (int tries = 0; tries < SPAWN_TRIES; tries++)
  {
    const Room *r = &lv->rooms[rand_range(0, lv->room_count - 1)];
    int x, y;

    random_room_tile(lv, r, lv->up_x, lv->up_y, &x, &y);

    int16_t id = monster_spawn(lv, type, x, y);

    if (id != NONE)
      return id;
  }

  return NONE;
}

// Percent chances that an armed monster turns up with a weapon, and with
// armor; each is rolled on its own.
#define ARMED_WEAPON_CHANCE 60
#define ARMED_ARMOR_CHANCE 40

int16_t monster_spawn(Level *lv, uint8_t type, int x, int y)
{
  if (type >= M_COUNT || !level_can_enter(lv, x, y))
    return NONE;

  for (int16_t i = 0; i < MAX_MONSTERS; i++)
  {
    if (!lv->monsters[i].alive)
    {
      lv->monsters[i] = (Monster){
        .alive = true,
        .type = type,
        .true_type = type,
        .x = x,
        .y = y,
        .hp = monster_types[type].max_hp,
        .disguise = monster_types[type].mimics ? rand() % I_COUNT : NONE,
        .weapon = NONE,
        .armor = NONE
      };

      if (monster_types[type].armed)
      {
        if (rand() % 100 < ARMED_WEAPON_CHANCE)
          lv->monsters[i].weapon = random_item_of_class(IC_WEAPON);

        if (rand() % 100 < ARMED_ARMOR_CHANCE)
          lv->monsters[i].armor = random_item_of_class(IC_ARMOR);
      }

      lv->tiles[y][x].monster = i;
      return i;
    }
  }

  return NONE;
}

void monster_move(Level *lv, int16_t id, int x, int y)
{
  Monster *m = &lv->monsters[id];

  lv->tiles[m->y][m->x].monster = NONE;
  m->x = x;
  m->y = y;
  lv->tiles[y][x].monster = id;
}

void monster_kill(Level *lv, int16_t id)
{
  Monster *m = &lv->monsters[id];

  lv->tiles[m->y][m->x].monster = NONE;
  m->alive = false;

  // What it carried falls where it died.
  if (m->weapon != NONE)
    item_spawn(lv, m->weapon, 1, m->x, m->y);

  if (m->armor != NONE)
    item_spawn(lv, m->armor, 1, m->x, m->y);
}

bool monster_next_to(const Level *lv, int16_t id, int px, int py)
{
  const Monster *m = &lv->monsters[id];

  return m->alive && !monster_types[m->type].peaceful &&
         m->disguise == NONE && abs(m->x - px) <= 1 && abs(m->y - py) <= 1;
}

void monsters_gain_energy(Level *lv)
{
  for (int i = 0; i < MAX_MONSTERS; i++)
    if (lv->monsters[i].alive)
      lv->monsters[i].energy += monster_types[lv->monsters[i].type].speed;
}

// Percent chance each turn that the player notices an invisible monster.
#define NOTICE_CHANCE 10

bool monster_unseen(const Level *lv, int16_t id)
{
  const Monster *m = &lv->monsters[id];

  return monster_types[m->type].invisible && !m->noticed;
}

void monsters_roll_notice(Level *lv)
{
  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    Monster *m = &lv->monsters[i];

    if (m->alive && monster_types[m->type].invisible)
    {
      m->was_noticed = m->noticed;
      m->attacked = false;
      m->noticed = rand() % 100 < NOTICE_CHANCE;
    }
  }
}

bool monster_can_act(const Level *lv, int16_t id)
{
  return lv->monsters[id].alive && lv->monsters[id].energy >= 1.0f;
}

bool monsters_ready(const Level *lv)
{
  for (int16_t i = 0; i < MAX_MONSTERS; i++)
    if (monster_can_act(lv, i))
      return true;

  return false;
}

void monsters_spend_energy(Level *lv)
{
  for (int16_t i = 0; i < MAX_MONSTERS; i++)
    if (monster_can_act(lv, i))
      lv->monsters[i].energy -= 1.0f;
}

// A web spinner leaves a web on the tile it moved off one move in this
// many.
#define WEB_CHANCE 12

// The most webs on a level at once. Spinners stop there until the player
// tears one down.
#define MAX_WEBS 12

static int count_webs(const Level *lv)
{
  int count = 0;

  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      if (lv->tiles[y][x].web)
        count++;

  return count;
}

// After a monster of kind `type` moves off (x, y): if it spins webs, maybe
// leave one there. Only on room floor and in corridors, never on doors or
// stairs, so a web never blocks the way between levels.
static void maybe_spin_web(Level *lv, uint8_t type, int x, int y)
{
  Tile *t = &lv->tiles[y][x];

  if (monster_types[type].spins_webs && !t->web &&
      (t->terrain == T_FLOOR || t->terrain == T_CORRIDOR) &&
      rand() % WEB_CHANCE == 0 && count_webs(lv) < MAX_WEBS)
    t->web = true;
}

void monsters_wander(Level *lv, int px, int py)
{
  static const int dx[8] = { -1,  0,  1, -1, 1, -1, 0, 1 };
  static const int dy[8] = { -1, -1, -1,  0, 0,  1, 1, 1 };

  for (int16_t i = 0; i < MAX_MONSTERS; i++)
  {
    Monster *m = &lv->monsters[i];

    if (!monster_can_act(lv, i) || monster_next_to(lv, i, px, py) ||
        m->disguise != NONE)
      continue;

    int dir = rand() % 8;
    int x = m->x + dx[dir];
    int y = m->y + dy[dir];

    if ((x != px || y != py) && monster_can_enter(lv, m->type, x, y))
    {
      int from_x = m->x;
      int from_y = m->y;

      monster_move(lv, i, x, y);
      maybe_spin_web(lv, m->type, from_x, from_y);
    }
  }
}
