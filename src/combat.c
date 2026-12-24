// Fighting: the player attacks a hostile monster by walking into it, and
// hostile monsters next to the player attack on their turn. Every attack
// hits HIT_CHANCE percent of the time and does 1 to its damage in HP. A
// wielded weapon adds its `attack` to the player's damage, and its
// `defense` and the worn armor's make monsters' attacks less likely to hit.

#include <a.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Percent chance that an attack hits.
#define HIT_CHANCE 70

// Most damage the player's bare hands do in one hit; a weapon adds to it.
#define PLAYER_DAMAGE 4

// Percent less likely a monster's attack is to hit, per point of the
// wielded weapon's and worn armor's defense.
#define DEFENSE_STEP 5

// Experience levels: reaching level 2 takes FIRST_LEVEL_XP experience in
// all, and each level after that twice as much as the one before. Each
// level adds LEVEL_HP_MIN to LEVEL_HP_MAX max HP, healed at once, and
// LEVEL_HIT_BONUS percent to the player's chance to hit, up to
// MAX_HIT_CHANCE.
#define FIRST_LEVEL_XP 10
#define MAX_LEVEL 20
#define LEVEL_HP_MIN 2
#define LEVEL_HP_MAX 4
#define LEVEL_HIT_BONUS 2
#define MAX_HIT_CHANCE 95

// Most extra damage a cold attack does; it does 1 to this many.
#define COLD_DAMAGE 6

// Most cold damage a blue jelly's passive chill does to a player of
// experience level 1; each level adds 1 more.
#define PASSIVE_COLD_DAMAGE 3

// Most damage an explosion does to each thing it hits; it does 1 to this
// many.
#define EXPLOSION_DAMAGE 8

// How long an explosion's flash stays on screen, in milliseconds.
#define EXPLOSION_DELAY 150

// Turns of stun one stun spell adds (STUN_MIN to STUN_MIN +
// STUN_MAX_ADDED - 1), and the most there can be. One goes at the end of
// the turn it's cast, so a single spell staggers the next 2 to 4 moves.
#define STUN_MIN 3
#define STUN_MAX_ADDED 3
#define STUN_CAP 8

// Fire breath: how far it reaches, the percent chance a monster lined up
// with the player breathes instead of moving, and its damage, FIRE_DICE
// d FIRE_DIE. The animation draws one tile every BREATH_STEP_DELAY
// milliseconds, then holds the whole line for BREATH_HOLD.
#define BREATH_RANGE 7
#define BREATH_CHANCE 25
#define FIRE_DICE 2
#define FIRE_DIE 6
#define BREATH_STEP_DELAY 40
#define BREATH_HOLD 200

// Turns a slowing touch slows the player for.
#define SLOW_MIN 10
#define SLOW_MAX 30

// A burst blinds for this many d20 turns.
#define BURST_BLIND_DICE 10

// Turns of poison one poisoned hit adds, and the most there can be.
#define POISON_MIN 4
#define POISON_MAX_ADDED 8
#define POISON_CAP 20

// "the " for a kind of monster, "" for a named one, for the middle of a
// sentence ("You hit the goblin", "You hit Helios").
static const char *the(const MonsterType *type)
{
  return isupper((unsigned char)type->name[0]) ? "" : "the ";
}

// A monster's name for a message: "the goblin", "Helios", or "something
// invisible" for an invisible one the player hasn't noticed this turn and
// doesn't sense. `start` capitalises
// it for the start of a sentence. Only one call per message, since the
// result is in a buffer that the next call reuses.
static const char *name_of(int16_t id, bool start)
{
  static char buf[64];
  const MonsterType *type = &monster_types[game.level->monsters[id].type];

  if (monster_unseen(game.level, id) && !player_senses(id))
    return start ? "Something invisible" : "something invisible";

  snprintf(buf, sizeof buf, "%s%s", start ? monster_the(type) : the(type),
           type->name);
  return buf;
}

// A random number from 0 up to, but not including, 1.
// In double, since a float can't hold RAND_MAX + 1 exactly and could
// round the result up to 1.
static double random_fraction(void)
{
  return rand() / (RAND_MAX + 1.0);
}

// value rounded down or up at random, in proportion to its fraction:
// 3.5 gives 3 or 4 equally often, 3.25 gives 4 one time in four.
static int random_round(float value)
{
  int whole = (int)value;

  return whole + (random_fraction() < value - whole ? 1 : 0);
}

// The item in a pack slot such as Player.weapon, or NULL if it's NONE.
static Item *equipped(int16_t slot)
{
  return slot == NONE ? NULL : &game.player.pack[slot];
}

// An attack with the given percent chance to hit.
static bool attack_hits_with(float chance)
{
  return random_fraction() * 100.0f < chance;
}

float player_hit_chance(void)
{
  float chance = HIT_CHANCE + (game.player.level - 1) * LEVEL_HIT_BONUS;

  return chance < MAX_HIT_CHANCE ? chance : MAX_HIT_CHANCE;
}

// The player's attack on monster `id`, more likely to hit at higher
// experience levels and less likely against worn armor.
static bool player_attack_hits(int16_t id)
{
  const Monster *m = &game.level->monsters[id];
  float chance = player_hit_chance();

  if (m->armor != NONE)
    chance -= item_types[m->armor].defense * DEFENSE_STEP;

  return attack_hits_with(chance);
}

int xp_for_next_level(void)
{
  if (game.player.level >= MAX_LEVEL)
    return 0;

  return FIRST_LEVEL_XP << (game.player.level - 1);
}

// Add experience, going up as many levels as it reaches.
static void gain_xp(int amount)
{
  Player *p = &game.player;

  p->xp += amount;

  while (xp_for_next_level() > 0 && p->xp >= xp_for_next_level())
  {
    int hp = LEVEL_HP_MIN + rand() % (LEVEL_HP_MAX - LEVEL_HP_MIN + 1);

    p->level++;
    p->max_hp += hp;
    p->hp += hp;

    // When hungry, the new points are cut by hunger too.
    if (p->hp > player_max_hp())
      p->hp = player_max_hp();

    message("Welcome to experience level %d!", p->level);
  }
}

// A monster's attack on the player, less likely to hit with a weapon's
// defense and the worn armor's.
float player_defense(void)
{
  const Item *weapon = equipped(game.player.weapon);
  const Item *armor = equipped(game.player.armor);
  float defense = 0.0f;

  if (weapon != NULL)
    defense += item_defense(weapon);

  if (armor != NULL)
    defense += item_defense(armor);

  return defense;
}

float monster_hit_chance(void)
{
  float chance = HIT_CHANCE - player_defense() * DEFENSE_STEP;

  return chance > 0.0f ? chance : 0.0f;
}

static bool monster_attack_hits(void)
{
  return attack_hits_with(monster_hit_chance());
}

// A positive value rounded up.
static int round_up(float value)
{
  int whole = (int)value;

  return whole < value ? whole + 1 : whole;
}

void player_damage_range(int *least, int *most)
{
  const Item *weapon = equipped(game.player.weapon);
  float bonus = weapon != NULL ? item_attack(weapon) : 0.0f;
  float scale = hunger_percent() / 100.0f;

  // A hit rolls 1 to PLAYER_DAMAGE, adds the weapon's attack (its fraction
  // rounded either way), scales by hunger and rounds either way again,
  // and always does at least 1.
  // All values are positive, so a cast rounds down.
  *least = (int)((1 + (int)bonus) * scale);
  *most = round_up((PLAYER_DAMAGE + round_up(bonus)) * scale);

  if (*least < 1)
    *least = 1;

  if (*most < 1)
    *most = 1;
}

static int damage_roll(int most)
{
  return 1 + rand() % most;
}

static void explode(int x, int y);

static bool resists(uint8_t resistance)
{
  return (game.player.resists & resistance) != 0;
}

// The player hurts themselves on a monster's passive attack, here always
// cold: 1 to PASSIVE_COLD_DAMAGE plus the player's level, unless the
// player resists cold. The monster gains half the damage as HP, and once
// it has more than its kind's max HP it divides: it keeps half (rounded
// up) and a new one nearby gets the rest.
static void apply_passive(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  const MonsterType *type = &monster_types[m->type];

  if (resists(RESIST_COLD))
  {
    message("You feel a mild chill.");
    return;
  }

  int damage = damage_roll(PASSIVE_COLD_DAMAGE + game.player.level - 1);

  game.player.hp -= damage;
  message("You are chilled by %s%s!", the(type), type->name);

  if (game.player.hp <= 0 && player_dies("You freeze to death..."))
    return;

  m->hp += damage / 2;

  if (m->hp <= type->max_hp)
    return;

  int16_t other = monster_spawn_near(game.level, m->type, m->x, m->y,
                                     game.player.x, game.player.y);

  // With no room for another, it just keeps the HP.
  if (other == NONE)
    return;

  int total = m->hp;

  m->hp = (total + 1) / 2;
  game.level->monsters[other].hp = total / 2;
  message("%s%s divides!", monster_the(type), type->name);
}

// When a shapeshifter dies in another shape, say what it really was.
static void reveal_shifter(int16_t id)
{
  const Monster *m = &game.level->monsters[id];

  if (m->type != m->true_type)
    message("It was a %s!", monster_types[m->true_type].name);
}

// Kill a monster the player is to blame for, giving the player its
// experience. One that explodes goes off.
static void kill_monster(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  const MonsterType *type = &monster_types[m->type];
  int x = m->x;
  int y = m->y;

  reveal_shifter(id);
  monster_kill(game.level, id);
  gain_xp(monster_types[m->true_type].xp);

  if (type->explodes)
  {
    message("%s%s explodes!", monster_the(type), type->name);
    explode(x, y);
  }
}

// Flash the 3x3 square around (x, y) in colour pair `pair`, where it's on
// screen and in view.
static void show_explosion(int x, int y, int pair)
{
  int left, top;

  redraw();
  view_origin(game.player.x, game.player.y, &left, &top);
  attron(COLOR_PAIR(pair) | A_BOLD);

  for (int ty = y - 1; ty <= y + 1; ty++)
    for (int tx = x - 1; tx <= x + 1; tx++)
      if (tx >= left && tx < left + VIEW_W && ty >= top && ty < top + VIEW_H &&
          game.level->tiles[ty][tx].visible)
        mvaddch(ty - top, tx - left, '*');

  attroff(COLOR_PAIR(pair) | A_BOLD);
  refresh();
  napms(EXPLOSION_DELAY);
}

// An explosion centred on (x, y): the player and every monster in the
// 3x3 square around it take 1 to EXPLOSION_DAMAGE each. Monsters it
// kills count as the player's kills, and other exploding ones it kills
// go off in turn.
static void explode(int x, int y)
{
  show_explosion(x, y, PAIR_EXPLOSION);

  for (int ty = y - 1; ty <= y + 1; ty++)
  {
    for (int tx = x - 1; tx <= x + 1; tx++)
    {
      if (tx < 0 || tx >= MAP_W || ty < 0 || ty >= MAP_H)
        continue;

      if (tx == game.player.x && ty == game.player.y && game.player.hp > 0)
      {
        game.player.hp -= damage_roll(EXPLOSION_DAMAGE);
        message("You are caught in the blast!");

        if (game.player.hp <= 0)
          player_dies("You die...");
      }

      int16_t id = game.level->tiles[ty][tx].monster;

      if (id == NONE)
        continue;

      Monster *m = &game.level->monsters[id];
      const MonsterType *type = &monster_types[m->type];

      m->hp -= damage_roll(EXPLOSION_DAMAGE);

      if (m->hp <= 0)
      {
        message("%s%s is killed by the blast!", monster_the(type), type->name);
        kill_monster(id);
      }
    }
  }
}

void player_attack(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  const MonsterType *type = &monster_types[m->type];

  if (!player_attack_hits(id))
    message("You miss %s.", name_of(id, false));
  else
  {
    const Item *weapon = equipped(game.player.weapon);
    int bonus = weapon != NULL ? random_round(item_attack(weapon)) : 0;

    // Hunger weakens every hit, though it always does at least 1.
    int damage = random_round((damage_roll(PLAYER_DAMAGE) + bonus) *
                              hunger_percent() / 100.0f);

    m->hp -= damage > 0 ? damage : 1;

    if (m->hp > 0)
      message("You hit %s.", name_of(id, false));
    else
    {
      // Its body shows what it was, so name it even if unseen.
      m->noticed = true;
      message("You kill %s!", name_of(id, false));
      kill_monster(id);
    }
  }

  // A monster that's still alive may hurt the player back for attacking
  // it, hit or miss.
  if (m->alive && type->passive != AE_NONE)
    apply_passive(id);

  // An explosion or a passive attack may have killed the player, which
  // ends the game here.
  if (game.player.hp > 0)
    end_turn();
}

// Acid corrodes the wielded weapon or the worn armor by one level, picking
// one at random if it could be either. Nothing happens if the player has
// neither, or if acid can't corrode them any further.
static void corrode_equipment(void)
{
  Item *weapon = equipped(game.player.weapon);
  Item *armor = equipped(game.player.armor);
  Item *targets[2];
  int n = 0;

  if (weapon != NULL && weapon->corrosion < MAX_CORROSION)
    targets[n++] = weapon;

  if (armor != NULL && armor->corrosion < MAX_CORROSION)
    targets[n++] = armor;

  if (n == 0)
    return;

  Item *it = targets[rand() % n];

  it->corrosion++;
  message("The acid corrodes your %s!", item_types[it->type].name);
}


// A hit's extra effect, after its damage, if the player survived it. The
// effect itself may kill the player, leaving hp at 0.
static void apply_attack_effect(const MonsterType *type)
{
  if (type->attack_effect == AE_NONE || rand() % 100 >= type->effect_chance)
    return;

  switch (type->attack_effect)
  {
    case AE_POISON:
    {
      Player *p = &game.player;

      if (resists(RESIST_POISON))
      {
        message("The poison doesn't seem to affect you.");
        break;
      }

      message("%s", p->poison > 0 ? "The poison grows stronger."
                                  : "You are poisoned!");
      p->poison += POISON_MIN + rand() % (POISON_MAX_ADDED - POISON_MIN + 1);

      if (p->poison > POISON_CAP)
        p->poison = POISON_CAP;
      break;
    }
    case AE_ACID:
      corrode_equipment();
      break;
    case AE_COLD:
      if (resists(RESIST_COLD))
      {
        message("The icy breath feels merely cool.");
        break;
      }

      game.player.hp -= damage_roll(COLD_DAMAGE);
      message("You are blasted by icy breath!");

      if (game.player.hp <= 0)
        player_dies("You freeze to death...");
      break;
    default:
      break;
  }
}

// Summoned monsters are worth at most this much experience per dungeon
// level plus experience level, so they get stronger deeper down and as
// the player does.
#define SUMMON_XP_PER_LEVEL 3
#define SUMMON_MAX 8

// Bring 1 to SUMMON_MAX monsters onto free floor around the player, of
// kinds that suit the depth and the player's level, never the caster's
// own kind and never mimics. Returns how many came.
static int summon_monsters(uint8_t caster_kind)
{
  Player *p = &game.player;
  int max_xp = SUMMON_XP_PER_LEVEL * (game.depth + p->level);
  int wanted = damage_roll(SUMMON_MAX);
  int came = 0;

  for (int i = 0; i < wanted; i++)
  {
    uint8_t kind = monster_pick(game.depth, max_xp, caster_kind, false);

    if (kind != M_COUNT &&
        monster_spawn_near(game.level, kind, p->x, p->y, p->x, p->y) != NONE)
      came++;
  }

  return came;
}

// Percent chance each turn that a shapeshifter changes shape, and that it
// then goes back to its own shape, if it's in another.
#define SHIFT_CHANCE 10
#define SHIFT_BACK_CHANCE 25

// Random kinds tried for a new shape before giving up for the turn.
#define SHIFT_TRIES 10

// A new shape for a shapeshifter now of kind `now`: its own, or a kind
// that could be summoned here, attacks, and doesn't destroy itself doing
// it. Returns `now` if none turned up.
static uint8_t choose_shape(uint8_t now, uint8_t true_type)
{
  int max_xp = SUMMON_XP_PER_LEVEL * (game.depth + game.player.level);

  if (now != true_type && rand() % 100 < SHIFT_BACK_CHANCE)
    return true_type;

  for (int i = 0; i < SHIFT_TRIES; i++)
  {
    uint8_t kind = monster_pick(game.depth, max_xp, now, false);

    if (kind != M_COUNT && !monster_types[kind].shapeshifts &&
        monster_types[kind].damage > 0 && !monster_types[kind].bursts)
      return kind;
  }

  return now;
}

void monsters_shapeshift(void)
{
  for (int16_t i = 0; i < MAX_MONSTERS; i++)
  {
    Monster *m = &game.level->monsters[i];

    if (!m->alive || !monster_types[m->true_type].shapeshifts ||
        rand() % 100 >= SHIFT_CHANCE)
      continue;

    uint8_t shape = choose_shape(m->type, m->true_type);

    if (shape == m->type)
      continue;

    const char *name = monster_types[shape].name;

    // Said before the change, while name_of still gives the old shape,
    // and only if the player sees it happen.
    if (game.level->tiles[m->y][m->x].visible &&
        !monster_unseen(game.level, i))
    {
      if (monster_types[shape].invisible)
        message("%s vanishes!", name_of(i, true));
      else
        message("%s turns into %s %s!", name_of(i, true),
                strchr("aeiou", name[0]) ? "an" : "a", name);
    }

    m->type = shape;
    m->noticed = false;
  }
}

// A spell cast at the player instead of an attack.
static void cast_spell(const MonsterType *type, uint8_t spell)
{
  Player *p = &game.player;

  switch (spell)
  {
    case SP_STUN:
      message("%s%s casts a spell! You stagger...", monster_the(type),
              type->name);
      p->stun += STUN_MIN + rand() % STUN_MAX_ADDED;

      if (p->stun > STUN_CAP)
        p->stun = STUN_CAP;
      break;
    case SP_SLOW:
    {
      int turns = SLOW_MIN + rand() % (SLOW_MAX - SLOW_MIN + 1);

      message("%s%s touches you! You feel yourself slow down.",
              monster_the(type), type->name);

      // A second touch doesn't add up; the longer one counts.
      if (turns > p->slow)
        p->slow = turns;
      break;
    }
    case SP_SUMMON:
    {
      int came = summon_monsters((uint8_t)(type - monster_types));

      if (came == 0)
        message("%s%s casts a spell, but nothing happens.",
                monster_the(type), type->name);
      else
        message("%s%s summons help!", monster_the(type), type->name);
      break;
    }
    default:
      break;
  }
}

// Maybe pick one of the monster's spells to cast instead of attacking:
// one roll, with each spell's chance in turn. Returns SP_NONE for an
// ordinary attack.
static uint8_t choose_spell(const MonsterType *type)
{
  int roll = rand() % 100;

  for (int i = 0; i < MAX_SPELLS; i++)
  {
    const KnownSpell *s = &type->spells[i];

    if (s->spell == SP_NONE)
      continue;

    if (roll < s->chance)
      return s->spell;

    roll -= s->chance;
  }

  return SP_NONE;
}

// Percent chance that the player notices an invisible monster on a turn
// it attacks, and that, once noticed, it moves away instead of attacking.
#define ATTACK_NOTICE_CHANCE 30
#define SLIP_AWAY_CHANCE 75

// A noticed invisible monster moves to a random free tile next to the
// player, other than its own, and is lost from sight again. Returns false,
// leaving it where it is, if there's no such tile.
static bool slip_away(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  int free_x[8], free_y[8];
  int n = 0;

  for (int dy = -1; dy <= 1; dy++)
    for (int dx = -1; dx <= 1; dx++)
    {
      int x = game.player.x + dx;
      int y = game.player.y + dy;

      if ((dx != 0 || dy != 0) && (x != m->x || y != m->y) &&
          monster_can_enter(game.level, m->type, x, y))
      {
        free_x[n] = x;
        free_y[n] = y;
        n++;
      }
    }

  if (n == 0)
    return false;

  message("You glimpse %s, but it slips away!", name_of(id, false));

  int pick = rand() % n;

  monster_move(game.level, id, free_x[pick], free_y[pick]);
  m->noticed = false;
  return true;
}

// A bursting monster's attack: it flashes, hurts and blinds the player,
// and is gone. The player gets no experience for it.
static void burst(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  const MonsterType *type = &monster_types[m->type];
  Player *p = &game.player;

  message("%s%s explodes!", monster_the(type), type->name);
  show_explosion(m->x, m->y, PAIR_LIGHT);
  monster_kill(game.level, id);

  p->hp -= damage_roll(type->damage);

  if (p->hp <= 0 && player_dies("You die..."))
    return;

  for (int i = 0; i < BURST_BLIND_DICE; i++)
    p->blind += damage_roll(20);

  message("You are blinded by the flash!");
}

// -1, 0 or 1, the sign of v.
static int sign(int v)
{
  return (v > 0) - (v < 0);
}

// True if the player is in a straight line from monster `id` (across,
// down or diagonal), 2 to BREATH_RANGE tiles away, with nothing but open
// ground between them. Sets (*dx, *dy) to the step towards the player.
static bool lined_up(int16_t id, int *dx, int *dy)
{
  const Monster *m = &game.level->monsters[id];
  int ddx = game.player.x - m->x;
  int ddy = game.player.y - m->y;

  if (ddx != 0 && ddy != 0 && abs(ddx) != abs(ddy))
    return false;

  int dist = abs(ddx) > abs(ddy) ? abs(ddx) : abs(ddy);

  if (dist < 2 || dist > BREATH_RANGE)
    return false;

  *dx = sign(ddx);
  *dy = sign(ddy);

  for (int s = 1; s < dist; s++)
    if (game.level->tiles[m->y + *dy * s][m->x + *dx * s].terrain == T_WALL)
      return false;

  return true;
}

// The tiles a breath from (x, y) going (dx, dy) reaches: up to
// BREATH_RANGE, stopping before a wall or the map edge.
static int breath_length(int x, int y, int dx, int dy)
{
  int n = 0;

  while (n < BREATH_RANGE)
  {
    int tx = x + dx * (n + 1);
    int ty = y + dy * (n + 1);

    if (tx < 0 || tx >= MAP_W || ty < 0 || ty >= MAP_H ||
        game.level->tiles[ty][tx].terrain == T_WALL)
      break;

    n++;
  }

  return n;
}

// Draw the breath growing a tile at a time along its line, in random
// shades of yellow, orange and red, where it's on screen and in view,
// then hold it a moment. The next redraw clears it.
static void show_breath(int x, int y, int dx, int dy, int length)
{
  int left, top;
  chtype glyph = dx == 0 ? '|' : dy == 0 ? '-' : dx == dy ? '\\' : '/';

  static const int fire_pairs[3] = {
    PAIR_FIRE_YELLOW, PAIR_FIRE_ORANGE, PAIR_FIRE_RED
  };

  redraw();
  view_origin(game.player.x, game.player.y, &left, &top);

  for (int s = 1; s <= length; s++)
  {
    int tx = x + dx * s;
    int ty = y + dy * s;

    if (tx >= left && tx < left + VIEW_W && ty >= top && ty < top + VIEW_H &&
        game.level->tiles[ty][tx].visible)
    {
      // Each tile a random shade, so the line flickers like flame.
      chtype colour = COLOR_PAIR(fire_pairs[rand() % 3]) | A_BOLD;

      mvaddch(ty - top, tx - left, glyph | colour);
      refresh();
      napms(BREATH_STEP_DELAY);
    }
  }

  refresh();
  napms(BREATH_HOLD);
}

// Fire damage to whoever stands on (x, y); water there halves it.
static int fire_damage(int x, int y)
{
  int damage = 0;

  for (int i = 0; i < FIRE_DICE; i++)
    damage += damage_roll(FIRE_DIE);

  if (is_water(game.level->tiles[y][x].terrain))
    damage /= 2;

  return damage;
}

// The breath reaches the player, who may resist it or die of it.
static void burn_player(void)
{
  if (resists(RESIST_FIRE))
  {
    message("You feel mildly warm.");
    return;
  }

  game.player.hp -= fire_damage(game.player.x, game.player.y);
  message("You are engulfed in flames!");

  if (game.player.hp <= 0)
    player_dies("You burn to death...");
}

// The breath reaches monster `id`, which takes the same damage unless it
// resists fire. One it kills gives the player no experience, but still
// explodes if it's the kind that does.
static void burn_monster(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  const MonsterType *type = &monster_types[m->type];

  if (type->resists & RESIST_FIRE)
    return;

  m->hp -= fire_damage(m->x, m->y);

  if (m->hp > 0)
    return;

  int x = m->x;
  int y = m->y;

  // Its body shows what it was, so name it even if invisible.
  m->noticed = true;
  message("%s burns to death!", name_of(id, true));
  reveal_shifter(id);
  monster_kill(game.level, id);

  if (type->explodes)
  {
    message("%s%s explodes!", monster_the(type), type->name);
    explode(x, y);
  }
}

// Monster `id` breathes fire along (dx, dy): the animation first, then
// everything on the line burns, the player included.
static void breathe(int16_t id, int dx, int dy)
{
  const Monster *m = &game.level->monsters[id];
  int x = m->x;
  int y = m->y;
  int length = breath_length(x, y, dx, dy);

  if (game.level->tiles[y][x].visible)
    message("%s breathes fire!", name_of(id, true));
  else
    message("A blast of fire roars towards you!");

  show_breath(x, y, dx, dy, length);

  for (int s = 1; s <= length && game.player.hp > 0; s++)
  {
    int tx = x + dx * s;
    int ty = y + dy * s;

    if (tx == game.player.x && ty == game.player.y)
      burn_player();

    int16_t other = game.level->tiles[ty][tx].monster;

    if (other != NONE)
      burn_monster(other);
  }
}

void monsters_breathe(void)
{
  for (int16_t i = 0; i < MAX_MONSTERS && game.player.hp > 0; i++)
  {
    Monster *m = &game.level->monsters[i];
    int dx, dy;

    if (!monster_can_act(game.level, i) ||
        !monster_types[m->type].fire_breath || m->disguise != NONE ||
        monster_next_to(game.level, i, game.player.x, game.player.y) ||
        !lined_up(i, &dx, &dy) || rand() % 100 >= BREATH_CHANCE)
      continue;

    breathe(i, dx, dy);
    // Breathing is its action this round, so it doesn't move as well.
    m->energy -= 1.0f;
  }
}

// One attack by a monster on the player, who may die of it. A monster
// with spells sometimes casts one instead.
static void monster_attack(int16_t id)
{
  const MonsterType *type = &monster_types[game.level->monsters[id].type];

  if (type->bursts)
  {
    burst(id);
    return;
  }

  uint8_t spell = choose_spell(type);

  if (spell != SP_NONE)
  {
    cast_spell(type, spell);
    return;
  }

  // An invisible monster is more likely to be noticed while attacking,
  // and once noticed it often slips off to another tile next to the
  // player instead of attacking this time.
  if (type->invisible)
  {
    game.level->monsters[id].attacked = true;
    game.level->monsters[id].noticed = rand() % 100 < ATTACK_NOTICE_CHANCE;

    if (game.level->monsters[id].noticed && rand() % 100 < SLIP_AWAY_CHANCE &&
        slip_away(id))
      return;
  }

  // An unseen attacker says "you", so it's clear who was attacked.
  bool unseen = monster_unseen(game.level, id);

  if (!monster_attack_hits())
  {
    message(unseen ? "%s misses you." : "%s misses.", name_of(id, true));
    return;
  }

  int weapon = game.level->monsters[id].weapon;
  int damage = damage_roll(type->damage);

  if (weapon != NONE)
  {
    damage += random_round(item_types[weapon].attack);

    if (unseen)
      message("%s hits you!", name_of(id, true));
    else
      message("%s hits you with its %s!", name_of(id, true),
              item_types[weapon].name);
  }
  else
    message(unseen ? "%s hits you!" : "%s hits!", name_of(id, true));

  game.player.hp -= damage;

  if (game.player.hp <= 0)
    player_dies("You die...");
  else
    apply_attack_effect(type);
}

void monsters_attack(void)
{
  for (int16_t i = 0; i < MAX_MONSTERS && game.player.hp > 0; i++)
  {
    if (!monster_next_to(game.level, i, game.player.x, game.player.y))
      continue;

    const MonsterType *type = &monster_types[game.level->monsters[i].type];

    // Some monsters, like gas spores, never attack.
    if (!monster_can_act(game.level, i) || type->damage == 0)
      continue;

    monster_attack(i);
  }
}

void mimic_reveal(int16_t id)
{
  Monster *m = &game.level->monsters[id];

  if (m->disguise == I_COIN)
    message("Wait! Those crowns are a mimic!");
  else
    message("Wait! That %s is a mimic!", item_types[m->disguise].name);

  m->disguise = NONE;

  // It strikes at once, whatever energy it has, then the turn goes on as
  // usual.
  monster_attack(id);

  if (game.player.hp > 0)
    end_turn();
}

bool hostile_next_to_player(void)
{
  for (int16_t i = 0; i < MAX_MONSTERS; i++)
    if (monster_next_to(game.level, i, game.player.x, game.player.y))
      return true;

  return false;
}
