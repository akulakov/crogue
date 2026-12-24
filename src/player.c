#include <a.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// Hunger: nutrition goes down by 1 a turn, to no lower than 0, and food
// adds to it, up to NUTRITION_MAX. Below each threshold the player is a
// stage hungrier, and has a smaller percent of max HP and damage.
#define NUTRITION_START  1200
#define NUTRITION_MAX    1500
#define HUNGRY_BELOW     300
#define HUNGRIER_BELOW   150
#define VERY_HUNGRY_AT   0

static const int hunger_percents[4] = { 100, 95, 90, 80 };

static int stage_for(int nutrition)
{
  return nutrition <= VERY_HUNGRY_AT ? 3
       : nutrition < HUNGRIER_BELOW  ? 2
       : nutrition < HUNGRY_BELOW    ? 1
       : 0;
}

int hunger_stage(void)
{
  return stage_for(game.player.nutrition);
}

const char *hunger_name(int stage)
{
  static const char *const names[4] = {
    "", "Hungry", "Hungrier", "Very Hungry"
  };

  return names[stage];
}

int hunger_percent(void)
{
  return hunger_percents[hunger_stage()];
}

int player_max_hp(void)
{
  // Rounded to the nearest point.
  return (game.player.max_hp * hunger_percent() + 50) / 100;
}

// How far an amulet of ESP reaches while the player can see, in tiles.
#define ESP_RANGE 15

bool player_senses(int16_t id)
{
  const Player *p = &game.player;
  const Monster *m = &game.level->monsters[id];

  if (p->amulet == NONE ||
      item_types[p->pack[p->amulet].type].effect != FX_ESP)
    return false;

  // A shapeshifter's mind stays its own, whatever its shape.
  if (!m->alive || monster_types[m->true_type].mindless)
    return false;

  int dx = m->x - p->x;
  int dy = m->y - p->y;

  return p->blind > 0 || dx * dx + dy * dy <= ESP_RANGE * ESP_RANGE;
}

bool player_dies(const char *how)
{
  Player *p = &game.player;

  p->poison = 0;

  if (p->amulet == NONE ||
      item_types[p->pack[p->amulet].type].effect != FX_LIFE_SAVING)
  {
    p->hp = 0;
    message("%s", how);
    return true;
  }

  p->pack[p->amulet].used = false;
  p->amulet = NONE;
  p->hp = player_max_hp();

  // The message lines may be nearly full after a hard round, and this
  // must not be cut off.
  clear_message();
  message("%s But wait! Your amulet crumbles to dust, and you live!", how);
  return false;
}

// Change nutrition, and when that changes the hunger stage, scale HP by
// the same amount as max HP, both down and back up. A living player keeps
// at least 1 HP.
static void set_nutrition(int nutrition)
{
  Player *p = &game.player;
  int old_percent = hunger_percent();

  p->nutrition = nutrition;

  int new_percent = hunger_percent();

  if (new_percent == old_percent || p->hp <= 0)
    return;

  p->hp = (p->hp * new_percent + old_percent / 2) / old_percent;

  if (p->hp < 1)
    p->hp = 1;

  if (p->hp > player_max_hp())
    p->hp = player_max_hp();

  static const char *const warnings[4] = {
    "", "You are getting hungry.", "You are hungrier.", "You are very hungry!"
  };

  if (new_percent < old_percent)
    message("%s", warnings[hunger_stage()]);
}

static void hunger_tick(Player *p)
{
  if (p->nutrition > 0)
    set_nutrition(p->nutrition - 1);
}

void init_player(Player *p, int x, int y)
{
  p->x = x;
  p->y = y;
  p->max_hp = 10;
  p->hp = p->max_hp;
  p->crowns = 0;
  p->amulet = NONE;
  p->poison = 0;
  p->stun = 0;
  p->stuck = 0;
  p->blind = 0;
  p->slow = 0;
  p->weapon = NONE;
  p->armor = NONE;
  p->nutrition = NUTRITION_START;
  p->resists = 0;
  p->xp = 0;
  p->level = 1;

  for (int i = 0; i < PACK_SIZE; i++)
    p->pack[i] = (Item){ .used = false, .next = NONE };
}

// Poison does 1 damage every this many turns while it lasts.
#define POISON_PERIOD 2

// One turn of poison, if the player is poisoned: maybe 1 damage, and one
// turn less of it.
static void poison_tick(Player *p)
{
  if (p->poison == 0)
    return;

  if (game.turn % POISON_PERIOD == 0)
    p->hp--;

  p->poison--;

  if (p->hp <= 0)
    player_dies("You die of poison...");
  else if (p->poison == 0)
    message("You feel better.");
}

// Percent chance each turn in water that each iron item the player
// carries, in use or not, rusts by one level.
#define SHALLOW_RUST_CHANCE 5
#define DEEP_RUST_CHANCE 15

// HP lost each turn in deep water.
#define DEEP_DRAIN 1

// One turn of standing in water, if the player is: iron may rust, and
// deep water drains health, which the player may die of.
static void water_tick(Player *p)
{
  uint8_t t = game.level->tiles[p->y][p->x].terrain;

  if (!is_water(t))
    return;

  int chance = t == T_DEEP ? DEEP_RUST_CHANCE : SHALLOW_RUST_CHANCE;

  for (int i = 0; i < PACK_SIZE; i++)
  {
    Item *it = &p->pack[i];

    if (it->used && item_types[it->type].iron && it->rust < MAX_RUST &&
        rand() % 100 < chance)
    {
      it->rust++;
      message("Your %s rusts!", item_types[it->type].name);
    }
  }

  if (t != T_DEEP)
    return;

  p->hp -= DEEP_DRAIN;
  message("The deep water drains your strength.");

  if (p->hp <= 0)
    player_dies("You drown...");
}

void player_tick(void)
{
  Player *p = &game.player;

  // Killed during the monsters' moves: don't die of poison as well.
  if (p->hp <= 0)
    return;

  poison_tick(p);

  if (p->hp == 0)
    return;

  water_tick(p);

  if (p->hp == 0)
    return;

  if (p->stun > 0 && --p->stun == 0)
    message("You feel steadier.");

  if (p->blind > 0)
  {
    p->blind--;

    if (p->blind == 0)
      message("You can see again.");
  }

  if (p->slow > 0)
  {
    p->slow--;

    if (p->slow == 0)
      message("You feel yourself speed up.");
  }

  hunger_tick(p);

  if (game.turn % 10 == 0 && p->hp < player_max_hp())
      p->hp++;

  if (p->amulet == NONE)
    return;

  const ItemType *type = &item_types[p->pack[p->amulet].type];

  switch (type->effect)
  {
    case FX_REGEN:
      if (game.turn % type->period == 0 && p->hp < player_max_hp())
        p->hp++;
      break;
    default:
      break;
  }
}

// Most steps one run can take; a safety net against endless loops.
#define RUN_MAX_STEPS (MAP_W * MAP_H)

// Turn a movement key into a step. Returns false for any other key.
static bool key_direction(int key, int *dx, int *dy)
{
  *dx = 0;
  *dy = 0;

  switch(key)
  {
    //move up
    case 'k':
      *dy = -1;
      break;
    //move down
    case 'j':
      *dy = 1;
      break;
    //move left
    case 'h':
      *dx = -1;
      break;
    //move right
    case 'l':
      *dx = 1;
      break;
    //move up-left
    case 'y':
      *dx = -1;
      *dy = -1;
      break;
    //move up-right
    case 'u':
      *dx = 1;
      *dy = -1;
      break;
    //move down-left
    case 'b':
      *dx = -1;
      *dy = 1;
      break;
    //move down-right
    case 'n':
      *dx = 1;
      *dy = 1;
      break;
    default:
      return false;
  }

  return true;
}

// How long a run waits before a step onto another quarter of the level,
// in milliseconds.
#define RUN_FLIP_DELAY 550

// Set while a run is going, so its steps stop short of webs the player
// has seen.
static bool running = false;

// Tries it takes to break out of a web: WEB_HOLD_MIN to WEB_HOLD_MIN +
// WEB_HOLD_ADDED - 1.
#define WEB_HOLD_MIN 2
#define WEB_HOLD_ADDED 3

// If a hidden mimic is at (x, y), it shows itself and attacks, using the
// player's turn, and this returns true.
static bool ambushed_at(int x, int y)
{
  if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
    return false;

  int16_t id = game.level->tiles[y][x].monster;

  if (id == NONE || game.level->monsters[id].disguise == NONE)
    return false;

  mimic_reveal(id);
  return true;
}

// Move one tile if nothing is in the way, ending the turn. Returns false
// if a wall or monster blocks it, using no turn unless it was a hidden
// mimic, which attacks.
static bool player_step(int dx, int dy)
{
  int x = game.player.x + dx;
  int y = game.player.y + dy;

  if (ambushed_at(x, y))
    return false;

  if (running && x >= 0 && x < MAP_W && y >= 0 && y < MAP_H &&
      game.level->tiles[y][x].web && game.level->tiles[y][x].explored)
    return false;

  if (!level_can_enter(game.level, x, y))
    return false;

  // A run stops at the edge of water, and in shallow water it stops
  // before the deep. Wading on through shallow water is fine.
  if (running)
  {
    uint8_t from = game.level->tiles[game.player.y][game.player.x].terrain;
    uint8_t to = game.level->tiles[y][x].terrain;

    if (to == T_DEEP || (is_water(to) && !is_water(from)))
      return false;
  }

  // A run about to flip the view to another quarter waits first, so the
  // player sees where it got to on this one.
  if (running)
  {
    int left, top, new_left, new_top;

    view_origin(game.player.x, game.player.y, &left, &top);
    view_origin(x, y, &new_left, &new_top);

    if (new_left != left || new_top != top)
      napms(RUN_FLIP_DELAY);
  }

  game.player.x = x;
  game.player.y = y;

  if (game.level->tiles[y][x].web)
  {
    game.player.stuck = WEB_HOLD_MIN + rand() % WEB_HOLD_ADDED;
    message("You are caught in a web!");
  }
  // Coins are picked up just by walking over them.
  int crowns = level_take_coins(game.level, x, y);

  if (crowns > 0)
  {
    game.player.crowns += crowns;
    message("You pick up %d crown%s.", crowns, crowns == 1 ? "" : "s");
  }

  int16_t id = game.level->tiles[y][x].first_item;

  if (id != NONE)
  {
    char name[80];

    item_name(&game.level->items[id], name, sizeof name);
    message("You see here %s %s.", strchr("aeiou", name[0]) ? "an" : "a",
            name);
  }

  end_turn();
  return true;
}

// A step into a peaceful monster: half the time it lets the player past and the
// two swap places, otherwise it stays put. Either way it uses a turn, so
// trying again isn't free.
static void bump_monster(int16_t id, int dx, int dy)
{
  const MonsterType *type = &monster_types[game.level->monsters[id].type];

  // Swapping would put it where the player is: not into deep water.
  bool can_swap = type->flies ||
    game.level->tiles[game.player.y][game.player.x].terrain != T_DEEP;

  if (can_swap && rand() % 2 == 0)
  {
    message("%s%s lets you past.", monster_the(type), type->name);
    monster_move(game.level, id, game.player.x, game.player.y);
    player_step(dx, dy);   // ends the turn
    return;
  }

  message("%s%s won't let you past.", monster_the(type), type->name);
  end_turn();
}

// A try to move while stuck in a web: it uses the turn, and the last try
// tears the web apart and frees the player.
static void struggle(void)
{
  Player *p = &game.player;

  if (--p->stuck > 0)
    message("You struggle against the web.");
  else
  {
    game.level->tiles[p->y][p->x].web = false;
    message("You tear through the web.");
  }

  end_turn();
}

// A direction key: step that way, attack the hostile monster that's
// there, or try to swap places with the peaceful one. Runs use
// player_step instead, so they stop at monsters.
static void walk(int dx, int dy)
{
  static const int stagger_dx[8] = { -1,  0,  1, -1, 1, -1, 0, 1 };
  static const int stagger_dy[8] = { -1, -1, -1,  0, 0,  1, 1, 1 };
  bool stunned = game.player.stun > 0;

  // Stunned, the player staggers a random way instead.
  if (stunned)
  {
    int dir = rand() % 8;

    dx = stagger_dx[dir];
    dy = stagger_dy[dir];
  }

  int x = game.player.x + dx;
  int y = game.player.y + dy;

  if (ambushed_at(x, y))
    return;

  int16_t id = x >= 0 && x < MAP_W && y >= 0 && y < MAP_H ?
               game.level->tiles[y][x].monster : NONE;

  // Stuck in a web, the player can still fight a hostile monster next to
  // them, but any other move is a struggle to get free.
  if (game.player.stuck > 0 &&
      (id == NONE || monster_types[game.level->monsters[id].type].peaceful))
  {
    struggle();
    return;
  }

  if (id == NONE)
  {
    // Staggering into a wall still uses the turn.
    if (!player_step(dx, dy) && stunned)
    {
      message("You stagger into the wall.");
      end_turn();
    }
  }
  else if (monster_types[game.level->monsters[id].type].peaceful &&
           monster_unseen(game.level, id))
    message("There is something invisible in your way.");
  else if (monster_types[game.level->monsters[id].type].peaceful)
    bump_monster(id, dx, dy);
  else
    player_attack(id);
}

static bool items_here(void)
{
  return game.level->tiles[game.player.y][game.player.x].first_item != NONE;
}

// ',': pick up the top item here into the first free pack slot. Uses a
// turn if it works.
static void pick_up(void)
{
  if (!items_here())
  {
    message("There is nothing here to pick up.");
    return;
  }

  int slot = NONE;

  for (int i = 0; i < PACK_SIZE && slot == NONE; i++)
    if (!game.player.pack[i].used)
      slot = i;

  if (slot == NONE)
  {
    message("Your pack is full.");
    return;
  }

  Item *it = &game.player.pack[slot];

  level_take_item(game.level, game.player.x, game.player.y, it);
  char name[80];

  item_name(it, name, sizeof name);
  message("%c - %s.", 'a' + slot, name);
  end_turn();
}


// For choose_from_pack and carrying: any item at all.
#define ANY_CLASS (-1)

// True if a pack slot holds an item of the given ItemClass, or any item
// for ANY_CLASS.
static bool fits_class(const Item *it, int item_class)
{
  return it->used &&
         (item_class == ANY_CLASS || item_types[it->type].item_class == item_class);
}

// List the pack's items of the given ItemClass (or all of them for
// ANY_CLASS) over the top of the map under `prompt`, then wait for a key.
// Items keep their own letters. Returns the pack slot of the letter
// pressed, or NONE for any key that isn't one of the items listed. The
// caller's next redraw restores the map.
static int choose_from_pack(const char *prompt, int item_class)
{
  int row = 0;

  mvprintw(row++, 0, "%s", prompt);
  clrtoeol();

  for (int i = 0; i < PACK_SIZE; i++)
  {
    const Item *it = &game.player.pack[i];

    if (!fits_class(it, item_class))
      continue;

    const char *note = i == game.player.amulet ||
                       i == game.player.armor  ? " (worn)"
                     : i == game.player.weapon ? " (wielded)"
                     : "";

    char name[80];

    item_name(it, name, sizeof name);
    mvprintw(row++, 0, " %c - %s%s", 'a' + i, name, note);
    clrtoeol();
  }

  refresh();

  int key = getch();
  int slot = key - 'a';

  if (slot < 0 || slot >= PACK_SIZE ||
      !fits_class(&game.player.pack[slot], item_class))
    return NONE;

  return slot;
}

// True if the player carries anything of the given ItemClass, or
// anything at all for ANY_CLASS.
static bool carrying(int item_class)
{
  for (int i = 0; i < PACK_SIZE; i++)
    if (fits_class(&game.player.pack[i], item_class))
      return true;

  return false;
}

// 'i': show what's carried. Takes no turn.
static void show_inventory(void)
{
  if (!carrying(ANY_CLASS))
  {
    message("You aren't carrying anything.");
    return;
  }

  choose_from_pack("You are carrying: (any key to close)", ANY_CLASS);
}

// 'P': put on an amulet from the pack. Only one can be worn at a time.
// Uses a turn if it works.
static void put_on(void)
{
  if (!carrying(IC_AMULET))
  {
    message("You have nothing to put on.");
    return;
  }

  int slot = choose_from_pack("Put on which item?", IC_AMULET);

  if (slot == NONE)
    return;

  const ItemType *type = &item_types[game.player.pack[slot].type];

  if (slot == game.player.amulet)
    message("You're already wearing that.");
  else
  {
    game.player.amulet = slot;
    message("You put on the %s.", type->name);
    end_turn();
  }
}

// 'w': wield a weapon from the pack in place of any other. Uses a turn
// if it works.
static void wield(void)
{
  if (!carrying(IC_WEAPON))
  {
    message("You have nothing to wield.");
    return;
  }

  int slot = choose_from_pack("Wield which item?", IC_WEAPON);

  if (slot == NONE)
    return;

  const ItemType *type = &item_types[game.player.pack[slot].type];

  if (slot == game.player.weapon)
    message("You're already wielding that.");
  else
  {
    game.player.weapon = slot;
    message("You wield the %s.", type->name);
    end_turn();
  }
}

// 'd': drop an item from the pack onto the floor. A wielded weapon is let
// go of first; worn armor and amulets have to be taken off. Uses a turn
// if it works.
static void drop(void)
{
  Player *p = &game.player;

  if (!carrying(ANY_CLASS))
  {
    message("You aren't carrying anything.");
    return;
  }

  int slot = choose_from_pack("Drop which item?", ANY_CLASS);

  if (slot == NONE)
    return;

  if (slot == p->armor || slot == p->amulet)
  {
    message("You can't drop something you're wearing.");
    return;
  }

  Item *it = &p->pack[slot];

  if (level_put_item(game.level, it, p->x, p->y) == NONE)
  {
    message("There's no room to drop anything here.");
    return;
  }

  if (slot == p->weapon)
    p->weapon = NONE;

  char name[80];

  item_name(it, name, sizeof name);
  message("You drop %s %s.", strchr("aeiou", name[0]) ? "an" : "a", name);
  it->used = false;
  end_turn();
}

// 'W': wear armor from the pack in place of any other. Uses a turn if it
// works.
static void wear(void)
{
  if (!carrying(IC_ARMOR))
  {
    message("You have nothing to wear.");
    return;
  }

  int slot = choose_from_pack("Wear which item?", IC_ARMOR);

  if (slot == NONE)
    return;

  const ItemType *type = &item_types[game.player.pack[slot].type];

  if (slot == game.player.armor)
    message("You're already wearing that.");
  else
  {
    game.player.armor = slot;
    message("You put on the %s.", type->name);
    end_turn();
  }
}

// 'T': take off the worn armor. Uses a turn.
static void take_off_armor(void)
{
  if (game.player.armor == NONE)
  {
    message("You aren't wearing any armor.");
    return;
  }

  const Item *it = &game.player.pack[game.player.armor];

  game.player.armor = NONE;
  message("You take off the %s.", item_types[it->type].name);
  end_turn();
}

// Out of this many tins, TIN_RESIST_ODDS give each resistance the monster
// inside has: 2 in 15 each for cold, poison and fire, never two at once.
#define TIN_RESIST_IN 15
#define TIN_RESIST_ODDS 2

// Maybe gain one of the resistances of the monster in a tin just eaten.
static void tin_effect(int kind)
{
  static const struct { uint8_t bit; const char *text; } gains[] = {
    { RESIST_COLD,   "A pleasant warmth spreads through you." },
    { RESIST_POISON, "Your blood feels strangely clean." },
    { RESIST_FIRE,   "You feel a momentary chill." }
  };
  int roll = rand() % TIN_RESIST_IN;

  for (size_t i = 0; i < sizeof gains / sizeof gains[0]; i++)
  {
    // Each resistance has its own TIN_RESIST_ODDS numbers of the roll.
    bool rolled = roll >= (int)i * TIN_RESIST_ODDS &&
                  roll < ((int)i + 1) * TIN_RESIST_ODDS;

    if (rolled && (monster_types[kind].resists & gains[i].bit) &&
        !(game.player.resists & gains[i].bit))
    {
      game.player.resists |= gains[i].bit;
      message("%s", gains[i].text);
    }
  }
}

// 'e': eat food from the pack, unless the player is too full for all of
// it. Uses a turn if it works.
static void eat(void)
{
  if (!carrying(IC_FOOD))
  {
    message("You have nothing to eat.");
    return;
  }

  int slot = choose_from_pack("Eat which item?", IC_FOOD);

  if (slot == NONE)
    return;

  Item *it = &game.player.pack[slot];
  const ItemType *type = &item_types[it->type];
  char name[80];

  item_name(it, name, sizeof name);

  if (game.player.nutrition + type->nutrition > NUTRITION_MAX)
    message("You're too full to eat the %s.", name);
  else
  {
    message("You eat the %s.", name);
    set_nutrition(game.player.nutrition + type->nutrition);

    if (it->type == I_TIN)
      tin_effect(it->content);

    if (--it->count <= 0)
      it->used = false;

    end_turn();
  }
}

// 'R': take off the worn amulet. Uses a turn.
static void remove_amulet(void)
{
  if (game.player.amulet == NONE)
  {
    message("You aren't wearing an amulet.");
    return;
  }

  const Item *it = &game.player.pack[game.player.amulet];

  game.player.amulet = NONE;
  message("You take off the %s.", item_types[it->type].name);
  end_turn();
}

static bool on_corridor(void)
{
  return game.level->tiles[game.player.y][game.player.x].terrain == T_CORRIDOR;
}

static bool on_door(void)
{
  return game.level->tiles[game.player.y][game.player.x].terrain == T_DOOR;
}

// Milliseconds to wait after each step of a run, so it can be seen.
#define RUN_STEP_DELAY 10

// True if a run must stop: an enemy is next to the player, or the player
// has died (of poison, say) on the way.
static bool run_interrupted(void)
{
  return game.player.hp <= 0 || game.player.stuck > 0 ||
         hostile_next_to_player();
}

// Show a run's latest step, then wait a moment before the next.
static void show_run_step(void)
{
  redraw();
  napms(RUN_STEP_DELAY);
}

// Walk along the corridor the player is in, or whose door the player is
// on, until leaving it. At each tile the way on is the one non-wall
// neighbour (up, down, left or right; the corridors are built from those
// steps) not already passed. The walk stops on the first tile off the
// corridor, such as the door at the far end, or before a dead end, a fork
// or a monster.
static void follow_corridor(bool passed[MAP_H][MAP_W], int steps)
{
  static const int dx[4] = { 0, 0, -1, 1 };
  static const int dy[4] = { -1, 1, 0, 0 };
  bool first = true;

  while (steps < RUN_MAX_STEPS && (on_corridor() || (first && on_door())))
  {
    first = false;

    int ways = 0;
    int step_x = 0;
    int step_y = 0;

    for (int d = 0; d < 4; d++)
    {
      int x = game.player.x + dx[d];
      int y = game.player.y + dy[d];

      if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
        continue;

      if (game.level->tiles[y][x].terrain != T_WALL && !passed[y][x])
      {
        ways++;
        step_x = dx[d];
        step_y = dy[d];
      }
    }

    if (ways != 1 || !player_step(step_x, step_y))
      return;

    passed[game.player.y][game.player.x] = true;
    steps++;
    show_run_step();

    if (run_interrupted())
      return;
  }
}

// g + direction: move that way until a wall or monster is in front. If
// that leaves the player in a corridor, keep following the corridor to
// its end. A diagonal run follows the corridor as soon as it steps onto
// a door or corridor, as if it had come in straight.
static void run_steps(int dx, int dy)
{
  // Tiles behind the player count as passed, so a corridor walk never
  // turns back, even when the first straight step was blocked.
  bool passed[MAP_H][MAP_W] = { { false } };
  int behind_x = game.player.x - dx;
  int behind_y = game.player.y - dy;

  passed[game.player.y][game.player.x] = true;

  if (behind_x >= 0 && behind_x < MAP_W && behind_y >= 0 && behind_y < MAP_H)
    passed[behind_y][behind_x] = true;

  int steps = 0;

  while (steps < RUN_MAX_STEPS && player_step(dx, dy))
  {
    passed[game.player.y][game.player.x] = true;
    steps++;
    show_run_step();

    // Stop next to an enemy, so a run never walks on while being hit.
    if (run_interrupted())
      return;

    // Stop on stairs so a run doesn't carry the player past them.
    uint8_t t = game.level->tiles[game.player.y][game.player.x].terrain;

    if (t == T_STAIRS_UP || t == T_STAIRS_DOWN)
      return;

    // Also stop on anything that can be picked up.
    if (items_here())
      return;

    // A diagonal step cuts a corner, so mark the two tiles beside it as
    // passed too. One may be a corridor tile it skipped, or the room
    // tile in front of the door, and either would look like a second way
    // on: a fork, where following stops.
    if (dx != 0 && dy != 0 && (on_corridor() || on_door()))
    {
      passed[game.player.y - dy][game.player.x] = true;
      passed[game.player.y][game.player.x - dx] = true;
      follow_corridor(passed, steps);
      return;
    }
  }

  if (on_corridor())
    follow_corridor(passed, steps);
}

static void run(int dx, int dy)
{
  running = true;
  run_steps(dx, dy);
  running = false;
}

// The name of the item in a pack slot such as Player.weapon, or "none".
static void slot_name(int16_t slot, char *buf, size_t size)
{
  if (slot == NONE)
    snprintf(buf, size, "none");
  else
    item_name(&game.player.pack[slot], buf, size);
}

// 'A': show the player's attributes and resistances over the map, then
// wait for any key. It fills all 24 rows of the screen. Takes no turn; the caller's next redraw restores the
// map.
static void show_attributes(void)
{
  const Player *p = &game.player;
  int next = xp_for_next_level();
  int stage = hunger_stage();
  int least, most;
  char name[64];
  int row = 0;

  erase();

  mvaddstr(row++, 0, "Attributes");

  mvprintw(row++, 2, "%-18s %d", "Experience level", p->level);

  if (next > 0)
    mvprintw(row++, 2, "%-18s %d (next level at %d)", "Experience", p->xp,
             next);
  else
    mvprintw(row++, 2, "%-18s %d (highest level)", "Experience", p->xp);

  if (player_max_hp() < p->max_hp)
    mvprintw(row++, 2, "%-18s %d / %d (%d when not hungry)", "Hit points",
             p->hp, player_max_hp(), p->max_hp);
  else
    mvprintw(row++, 2, "%-18s %d / %d", "Hit points", p->hp, p->max_hp);

  if (stage == 0)
    mvprintw(row++, 2, "%-18s %s", "Hunger", "not hungry");
  else
    mvprintw(row++, 2, "%-18s %s (%d%% of max HP and damage)", "Hunger",
             hunger_name(stage), hunger_percent());

  // Turns left in brackets, kept short so all five fit on one line.
  mvprintw(row, 2, "%-18s", "Conditions (turns)");

  const char *sep = " ";

  if (p->poison > 0)
  {
    printw("%spoisoned (%d)", sep, p->poison);
    sep = ", ";
  }

  if (p->stun > 0)
  {
    printw("%sstunned (%d)", sep, p->stun);
    sep = ", ";
  }

  if (p->stuck > 0)
  {
    printw("%sstuck", sep);
    sep = ", ";
  }

  if (p->blind > 0)
  {
    printw("%sblind (%d)", sep, p->blind);
    sep = ", ";
  }

  if (p->slow > 0)
  {
    printw("%sslow (%d)", sep, p->slow);
    sep = ", ";
  }

  if (sep[0] == ' ')
    printw(" none");

  row++;

  mvprintw(row++, 2, "%-18s %d", "Depth", game.depth);
  mvprintw(row++, 2, "%-18s %d", "Crowns", p->crowns);
  row++;

  mvaddstr(row++, 0, "Equipment");
  slot_name(p->weapon, name, sizeof name);
  mvprintw(row++, 2, "%-18s %s", "Weapon", name);
  slot_name(p->armor, name, sizeof name);
  mvprintw(row++, 2, "%-18s %s", "Armor", name);
  slot_name(p->amulet, name, sizeof name);
  mvprintw(row++, 2, "%-18s %s", "Amulet", name);
  row++;

  mvaddstr(row++, 0, "Combat");
  player_damage_range(&least, &most);
  mvprintw(row++, 2, "%-18s %.0f%%", "Chance to hit", player_hit_chance());
  mvprintw(row++, 2, "%-18s %d to %d", "Damage per hit", least, most);
  mvprintw(row++, 2, "%-18s %g (monsters hit you %.0f%% of the time)",
           "Defense", player_defense(), monster_hit_chance());
  row++;

  // All on one line, so the screen still fits in 24 rows.
  mvaddstr(row++, 0, "Resistances");
  mvprintw(row++, 2, "Cold: %-5s Fire: %-5s Poison: %s",
           p->resists & RESIST_COLD ? "yes" : "no",
           p->resists & RESIST_FIRE ? "yes" : "no",
           p->resists & RESIST_POISON ? "yes" : "no");
  row++;

  mvaddstr(row, 0, "Press any key to return.");

  refresh();
  getch();
}

// '?': list every command over the map, then wait for any key. Takes no
// turn; the caller's next redraw restores the map.
static void show_help(void)
{
  static const char *const lines[] = {
    "Commands",
    "",
    "  y k u     move one step; diagonals with y u b n; walk into",
    "  h   l     an enemy to attack it",
    "  b j n",
    "",
    "  g + dir   run until something is in the way, then follow",
    "            a corridor to its end",
    "  > / <     go down / up the stairs",
    "",
    "  c         chat: hear a remark from someone next to you",
    "  t         talk: hold a conversation with someone next to you",
    "  , / d     pick up / drop an item",
    "  i / e     show inventory / eat",
    "  M / A     map of the whole level / attributes and resistances",
    "  w         wield a weapon",
    "  W / T     wear / take off armor",
    "  P / R     put on / take off an amulet",
    "",
    "  ?         this help",
    "  S         save and quit",
    "  q         quit without saving",
    "",
    "Press any key to return."
  };

  erase();

  for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++)
    mvaddstr(i, 0, lines[i]);

  refresh();
  getch();
}

void handle_input(int input)
{
  int dx, dy;

  if (input == 'g')
  {
    // Run: g, then a direction key. Any other key cancels.
    // Stunned or stuck in a web, there's no running: just one step.
    if (key_direction(getch(), &dx, &dy))
    {
      if (game.player.stun > 0 || game.player.stuck > 0)
        walk(dx, dy);
      else
        run(dx, dy);
    }
  }
  else if (input == '>')
  {
    if (game.level->tiles[game.player.y][game.player.x].terrain == T_STAIRS_DOWN)
      go_to_level(game.depth + 1);
  }
  else if (input == '<')
  {
    if (game.level->tiles[game.player.y][game.player.x].terrain == T_STAIRS_UP)
      go_to_level(game.depth - 1);
  }
  else if (input == ',')
    pick_up();
  else if (input == 'd')
    drop();
  else if (input == 'i')
    show_inventory();
  else if (input == 'M')
    show_level_map();
  else if (input == 'A')
    show_attributes();
  else if (input == 'P')
    put_on();
  else if (input == 'w')
    wield();
  else if (input == 'e')
    eat();
  else if (input == 'W')
    wear();
  else if (input == 'T')
    take_off_armor();
  else if (input == 'R')
    remove_amulet();
  else if (input == 'c')
    chat();
  else if (input == 't')
    talk();
  else if (input == '?')
    show_help();
  else if (input == '.')
    end_turn();
  else if (key_direction(input, &dx, &dy))
    walk(dx, dy);
}
