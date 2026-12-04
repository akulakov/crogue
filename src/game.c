#include <game.h>

#include <stdlib.h>

static const char *const helios_lines[] = {
  "They named me after the sun. I have never seen it.",
  "Mind the corridors. They go on longer than you'd think.",
  "Crowns? Down here they buy nothing but weight.",
  "The others don't talk. I think they've forgotten how.",
  "If you find the way up, come back and tell me what it's like.",
  NULL
};

// Nodes of Helios's conversation, by name.
enum { H_START, H_WHO, H_SUN, H_REAL, H_DEPTHS, H_ADVICE, H_OTHERS };

static const DialogueNode helios_talk[] = {
  [H_START] = {
    "Another walker in the dark. Most of you don't stop to talk. "
    "What do you want?", {
      { "Who are you?",                       H_WHO },
      { "What's further down?",               H_DEPTHS },
      { "Why don't the other goblins talk?",  H_OTHERS },
      { "Nothing. Goodbye.",                  DIALOGUE_END } } },
  [H_WHO] = {
    "Helios. The old ones said it was a name for the sun: a great lamp "
    "that hangs in the sky and never needs oil.", {
      { "Have you ever seen it?",             H_SUN },
      { "Let me ask something else.",         H_START } } },
  [H_SUN] = {
    "Never. I've climbed every stair I could find, and there's always "
    "another ceiling. Maybe the sun is a story they tell hatchlings.", {
      { "It's real. I've seen it.",           H_REAL },
      { "Maybe it is.",                       H_START } } },
  [H_REAL] = {
    "You... truly? Then the stairs must end somewhere. If you find the "
    "way, come back and tell me. I'll be here. Where else would I be?", {
      { "Let me ask something else.",         H_START },
      { "I will. Goodbye, Helios.",           DIALOGUE_END } } },
  [H_DEPTHS] = {
    "Deeper is meaner. Orcs first, then trolls, big as doors. Trolls are "
    "slow to anger, and slower to forget.", {
      { "Any advice?",                        H_ADVICE },
      { "Let me ask something else.",         H_START } } },
  [H_ADVICE] = {
    "Pick up what glitters, but don't trust everything that shines. And "
    "if a corridor goes on too long, turn back.", {
      { "Thanks. Something else...",          H_START },
      { "Thanks. Goodbye.",                   DIALOGUE_END } } },
  [H_OTHERS] = {
    "They forgot how. Talking is like a tunnel: stop digging and it fills "
    "in. I talk to the walls so mine stays open.", {
      { "Let me ask something else.",         H_START },
      { "Goodbye, Helios.",                   DIALOGUE_END } } },
};

const MonsterType monster_types[M_COUNT] = {
  [M_GOBLIN] = { .name = "goblin", .glyph = 'g', .max_hp = 5, .frequency = 6 },
  [M_HELIOS] = {
    .name = "Helios", .glyph = 'g', .max_hp = 5, .lines = helios_lines,
    .dialogue = helios_talk
  },
  [M_ORC]    = { .name = "orc",    .glyph = 'o', .max_hp = 8,  .frequency = 3 },
  [M_TROLL]  = { .name = "troll",  .glyph = 'T', .max_hp = 15, .frequency = 1 },
};

// Monsters placed on each new level.
#define MONSTERS_MIN 1
#define MONSTERS_MAX 3


// A random monster kind, each picked in proportion to its frequency.
static uint8_t random_monster_kind(void)
{
  int total = 0;

  for (int i = 0; i < M_COUNT; i++)
    total += monster_types[i].frequency;

  int roll = rand() % total;

  for (int i = 0; i < M_COUNT; i++)
  {
    roll -= monster_types[i].frequency;

    if (roll < 0)
      return i;
  }

  return M_GOBLIN;   // not reached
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
};

// One level in this many gets an amulet.
#define AMULET_CHANCE 4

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

// Random placements tried per wanted room before giving up on it.
#define ROOM_TRIES 50

// Whole levels tried before falling back to a single room, which always
// works. Each try rerolls the room count and placement.
#define LEVEL_TRIES 200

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

// Inside any room's floor or walls.
static bool in_room_area(const Level *lv, int x, int y)
{
  for (int i = 0; i < lv->room_count; i++)
  {
    const Room *r = &lv->rooms[i];

    if (x >= r->x - 1 && x <= r->x + r->w &&
        y >= r->y - 1 && y <= r->y + r->h)
      return true;
  }

  return false;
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
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      open[y][x] = in_inner_map(x, y) &&
                   !in_room_area(lv, x, y) &&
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
  bool open[MAP_H][MAP_W];
  find_open_tiles(lv, open);

  int a_doors[MAX_DOORS], a_exits[MAX_DOORS];
  int b_doors[MAX_DOORS], b_exits[MAX_DOORS];
  int na = find_doors(lv, open, a, a_doors, a_exits);
  int nb = find_doors(lv, open, b, b_doors, b_exits);

  // For each exit tile, the door it belongs to, or NONE.
  int a_door_at[TILE_COUNT], b_door_at[TILE_COUNT];
  // Tile each tile was reached from: NONE for a start tile, UNSEEN if the
  // search hasn't got there.
  enum { UNSEEN = -2 };
  int came_from[TILE_COUNT];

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
  int queue[TILE_COUNT];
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
// them instead. Returns true if every room ended up connected.
static bool connect_all_rooms(Level *lv)
{
  int n = lv->room_count;

  typedef struct { int a, b, dist; } Pair;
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
      Pair p = { i, j, abs(ddx) + abs(ddy) };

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

    for (int r = 0; r < n; r++)
      if (group[r] == gb)
        group[r] = ga;

    groups--;
  }

  return groups == 1;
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
    r.x = rand_range(1, MAP_W - 1 - r.w);
    r.y = rand_range(1, MAP_H - 1 - r.h);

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

void level_init(Level *lv, int depth)
{
  // If the rooms can't all be joined, throw the layout away and try a new
  // one. A single room needs no corridors, so the last resort always works.
  for (int attempt = 0; ; attempt++)
  {
    int wanted = attempt < LEVEL_TRIES ? rand_range(1, MAX_ROOMS) : 1;

    place_rooms(lv, wanted);

    if (connect_all_rooms(lv))
      break;
  }

  place_stairs(lv, depth);

  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    lv->monsters[i] = (Monster){ .alive = false };
  }

  for (int i = 0; i < MAX_ITEMS; i++)
  {
    lv->items[i] = (Item){ .used = false, .next = NONE };
  }
}

void level_populate(Level *lv)
{
  int x, y;
  int monsters = rand_range(MONSTERS_MIN, MONSTERS_MAX);

  for (int i = 0; i < monsters; i++)
    monster_spawn_in_room(lv, random_monster_kind());

  // random_room_tile only picks plain floor, so coins never land on the
  // stairs; avoiding up_x/up_y also keeps them off level 1's start spot.
  int piles = rand_range(COIN_PILES_MIN, COIN_PILES_MAX);

  for (int i = 0; i < piles; i++)
  {
    const Room *r = &lv->rooms[rand_range(0, lv->room_count - 1)];

    random_room_tile(lv, r, lv->up_x, lv->up_y, &x, &y);
    item_spawn(lv, I_COIN, rand_range(1, COIN_PILE_MAX), x, y);
  }

  if (rand() % AMULET_CHANCE == 0)
  {
    // Pick one of the amulet kinds at random.
    uint8_t amulets[I_COUNT];
    int n = 0;

    for (int i = 0; i < I_COUNT; i++)
      if (item_types[i].item_class == IC_AMULET)
        amulets[n++] = i;

    const Room *r = &lv->rooms[rand_range(0, lv->room_count - 1)];

    random_room_tile(lv, r, lv->up_x, lv->up_y, &x, &y);
    item_spawn(lv, amulets[rand_range(0, n - 1)], 1, x, y);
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
        .x = x,
        .y = y,
        .hp = monster_types[type].max_hp
      };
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

void monsters_wander(Level *lv, int px, int py)
{
  static const int dx[8] = { -1,  0,  1, -1, 1, -1, 0, 1 };
  static const int dy[8] = { -1, -1, -1,  0, 0,  1, 1, 1 };

  for (int16_t i = 0; i < MAX_MONSTERS; i++)
  {
    Monster *m = &lv->monsters[i];

    if (!m->alive)
      continue;

    int dir = rand() % 8;
    int x = m->x + dx[dir];
    int y = m->y + dy[dir];

    if ((x != px || y != py) && level_can_enter(lv, x, y))
      monster_move(lv, i, x, y);
  }
}
