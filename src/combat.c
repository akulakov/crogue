// Fighting: the player attacks a hostile monster by walking into it, and
// hostile monsters next to the player attack on their turn. Every attack
// hits HIT_CHANCE percent of the time and does 1 to its damage in HP. A
// wielded weapon adds its `attack` to the player's damage, and its
// `defense` and the worn armor's make monsters' attacks less likely to hit.

#include <a.h>

#include <ctype.h>
#include <stdlib.h>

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

// The wielded weapon's ItemType, or NULL when fighting bare-handed.
static const ItemType *wielded(void)
{
  if (game.player.weapon == NONE)
    return NULL;

  return &item_types[game.player.pack[game.player.weapon].type];
}

// An attack with the given percent chance to hit.
static bool attack_hits_with(float chance)
{
  return random_fraction() * 100.0f < chance;
}

// The player's attack, more likely to hit at higher experience levels.
static bool player_attack_hits(void)
{
  float chance = HIT_CHANCE + (game.player.level - 1) * LEVEL_HIT_BONUS;

  return attack_hits_with(chance < MAX_HIT_CHANCE ? chance : MAX_HIT_CHANCE);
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
    message("Welcome to experience level %d!", p->level);
  }
}

// A monster's attack on the player, less likely to hit with a weapon's
// defense and the worn armor's.
static bool monster_attack_hits(void)
{
  const ItemType *weapon = wielded();
  float defense = weapon != NULL ? weapon->defense : 0.0f;

  if (game.player.armor != NONE)
    defense += item_types[game.player.pack[game.player.armor].type].defense;

  return attack_hits_with(HIT_CHANCE - defense * DEFENSE_STEP);
}

static int damage_roll(int most)
{
  return 1 + rand() % most;
}

void player_attack(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  const MonsterType *type = &monster_types[m->type];

  if (!player_attack_hits())
    message("You miss %s%s.", the(type), type->name);
  else
  {
    const ItemType *weapon = wielded();
    int bonus = weapon != NULL ? random_round(weapon->attack) : 0;

    m->hp -= damage_roll(PLAYER_DAMAGE) + bonus;

    if (m->hp > 0)
      message("You hit %s%s.", the(type), type->name);
    else
    {
      message("You kill %s%s!", the(type), type->name);
      monster_kill(game.level, id);
      gain_xp(type->xp);
    }
  }

  end_turn();
}

// A hit's extra effect, after its damage, if the player survived it.
static void apply_attack_effect(const MonsterType *type)
{
  if (type->attack_effect == AE_NONE || rand() % 100 >= type->effect_chance)
    return;

  switch (type->attack_effect)
  {
    case AE_POISON:
    {
      Player *p = &game.player;

      message("%s", p->poison > 0 ? "The poison grows stronger."
                                  : "You are poisoned!");
      p->poison += POISON_MIN + rand() % (POISON_MAX_ADDED - POISON_MIN + 1);

      if (p->poison > POISON_CAP)
        p->poison = POISON_CAP;
      break;
    }
    default:
      break;
  }
}

void monsters_attack(void)
{
  for (int16_t i = 0; i < MAX_MONSTERS && game.player.hp > 0; i++)
  {
    if (!monster_next_to(game.level, i, game.player.x, game.player.y))
      continue;

    const MonsterType *type = &monster_types[game.level->monsters[i].type];

    if (!monster_can_act(game.level, i))
      continue;

    if (!monster_attack_hits())
    {
      message("%s%s misses.", monster_the(type), type->name);
      continue;
    }

    game.player.hp -= damage_roll(type->damage);
    message("%s%s hits!", monster_the(type), type->name);

    if (game.player.hp <= 0)
    {
      game.player.hp = 0;
      message("You die...");
    }
    else
      apply_attack_effect(type);
  }
}

bool hostile_next_to_player(void)
{
  for (int16_t i = 0; i < MAX_MONSTERS; i++)
    if (monster_next_to(game.level, i, game.player.x, game.player.y))
      return true;

  return false;
}
