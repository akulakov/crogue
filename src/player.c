#include <a.h>

#include <stdlib.h>
#include <string.h>


void init_player(Player *p, int x, int y)
{
  p->x = x;
  p->y = y;
  p->max_hp = 10;
  p->hp = p->max_hp;
  p->crowns = 0;
  p->amulet = NONE;
  p->poison = 0;
  p->weapon = NONE;
  p->armor = NONE;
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
  {
    p->hp = 0;
    p->poison = 0;
    message("You die of poison...");
  }
  else if (p->poison == 0)
    message("You feel better.");
}

void player_tick(void)
{
  Player *p = &game.player;

  poison_tick(p);

  if (p->hp == 0)
    return;
  if (game.turn % 10 == 0 && p->hp < p->max_hp)
      p->hp++;

  if (p->amulet == NONE)
    return;

  const ItemType *type = &item_types[p->pack[p->amulet].type];

  switch (type->effect)
  {
    case FX_REGEN:
      if (game.turn % type->period == 0 && p->hp < p->max_hp)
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

// Move one tile if nothing is in the way, ending the turn. Returns false,
// using no turn, if a wall or monster blocks it.
static bool player_step(int dx, int dy)
{
  int x = game.player.x + dx;
  int y = game.player.y + dy;

  if (!level_can_enter(game.level, x, y))
    return false;

  game.player.x = x;
  game.player.y = y;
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
    const char *name = item_types[game.level->items[id].type].name;

    message("You see here %s %s.", strchr("aeiou", name[0]) ? "an" : "a", name);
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

  if (rand() % 2 == 0)
  {
    message("%s%s lets you past.", monster_the(type), type->name);
    monster_move(game.level, id, game.player.x, game.player.y);
    player_step(dx, dy);   // ends the turn
    return;
  }

  message("%s%s won't let you past.", monster_the(type), type->name);
  end_turn();
}

// A direction key: step that way, attack the hostile monster that's
// there, or try to swap places with the peaceful one. Runs use
// player_step instead, so they stop at monsters.
static void walk(int dx, int dy)
{
  int x = game.player.x + dx;
  int y = game.player.y + dy;

  int16_t id = x >= 0 && x < MAP_W && y >= 0 && y < MAP_H ?
               game.level->tiles[y][x].monster : NONE;

  if (id == NONE)
    player_step(dx, dy);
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
  message("%c - %s.", 'a' + slot, item_types[it->type].name);
  end_turn();
}


// List the pack over the top of the map under `prompt`, then wait for a
// key. Returns the pack slot of the letter pressed, or NONE for any key
// that isn't a carried item. The caller's next redraw restores the map.
static int choose_from_pack(const char *prompt)
{
  int row = 0;

  mvprintw(row++, 0, "%s", prompt);
  clrtoeol();

  for (int i = 0; i < PACK_SIZE; i++)
  {
    const Item *it = &game.player.pack[i];

    if (!it->used)
      continue;

    const char *note = i == game.player.amulet ||
                       i == game.player.armor  ? " (worn)"
                     : i == game.player.weapon ? " (wielded)"
                     : "";

    mvprintw(row++, 0, " %c - %s%s", 'a' + i, item_types[it->type].name, note);
    clrtoeol();
  }

  refresh();

  int key = getch();
  int slot = key - 'a';

  if (slot < 0 || slot >= PACK_SIZE || !game.player.pack[slot].used)
    return NONE;

  return slot;
}

static bool pack_empty(void)
{
  for (int i = 0; i < PACK_SIZE; i++)
    if (game.player.pack[i].used)
      return false;

  return true;
}

// 'i': show what's carried. Takes no turn.
static void show_inventory(void)
{
  if (pack_empty())
  {
    message("You aren't carrying anything.");
    return;
  }

  choose_from_pack("You are carrying: (any key to close)");
}

// 'P': put on an amulet from the pack. Only one can be worn at a time.
// Uses a turn if it works.
static void put_on(void)
{
  if (pack_empty())
  {
    message("You aren't carrying anything.");
    return;
  }

  int slot = choose_from_pack("Put on which item?");

  if (slot == NONE)
    return;

  const ItemType *type = &item_types[game.player.pack[slot].type];

  if (type->item_class != IC_AMULET)
    message("You can't put that on.");
  else if (slot == game.player.amulet)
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
  if (pack_empty())
  {
    message("You aren't carrying anything.");
    return;
  }

  int slot = choose_from_pack("Wield which item?");

  if (slot == NONE)
    return;

  const ItemType *type = &item_types[game.player.pack[slot].type];

  if (type->item_class != IC_WEAPON)
    message("You can't wield that.");
  else if (slot == game.player.weapon)
    message("You're already wielding that.");
  else
  {
    game.player.weapon = slot;
    message("You wield the %s.", type->name);
    end_turn();
  }
}

// 'W': wear armor from the pack in place of any other. Uses a turn if it
// works.
static void wear(void)
{
  if (pack_empty())
  {
    message("You aren't carrying anything.");
    return;
  }

  int slot = choose_from_pack("Wear which item?");

  if (slot == NONE)
    return;

  const ItemType *type = &item_types[game.player.pack[slot].type];

  if (type->item_class != IC_ARMOR)
    message("You can't wear that.");
  else if (slot == game.player.armor)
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

// Milliseconds to wait after each step of a run, so it can be seen.
#define RUN_STEP_DELAY 10

// True if a run must stop: an enemy is next to the player, or the player
// has died (of poison, say) on the way.
static bool run_interrupted(void)
{
  return game.player.hp <= 0 || hostile_next_to_player();
}

// Show a run's latest step, then wait a moment before the next.
static void show_run_step(void)
{
  redraw();
  napms(RUN_STEP_DELAY);
}

// Walk along the corridor the player is in until leaving it. At each tile
// the way on is the one non-wall neighbour (up, down, left or right; the
// corridors are built from those steps) not already passed. The walk
// stops on the first tile off the corridor, such as a door, or before a
// dead end, a fork or a monster.
static void follow_corridor(bool passed[MAP_H][MAP_W], int steps)
{
  static const int dx[4] = { 0, 0, -1, 1 };
  static const int dy[4] = { -1, 1, 0, 0 };

  while (steps < RUN_MAX_STEPS && on_corridor())
  {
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
// its end.
static void run(int dx, int dy)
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
  }

  if (on_corridor())
    follow_corridor(passed, steps);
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
    "  ,         pick up an item",
    "  i         show inventory",
    "  M         map of the whole level",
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
    if (key_direction(getch(), &dx, &dy))
      run(dx, dy);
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
  else if (input == 'i')
    show_inventory();
  else if (input == 'M')
    show_level_map();
  else if (input == 'P')
    put_on();
  else if (input == 'w')
    wield();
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
