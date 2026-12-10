// Fighting: the player attacks a hostile monster by walking into it, and
// hostile monsters next to the player attack on their turn. Every attack
// hits HIT_CHANCE percent of the time and does 1 to its damage in HP.

#include <a.h>

#include <ctype.h>
#include <stdlib.h>

// Percent chance that an attack hits.
#define HIT_CHANCE 70

// Most damage the player's bare hands do in one hit.
#define PLAYER_DAMAGE 4

// "the " for a kind of monster, "" for a named one, for the middle of a
// sentence ("You hit the goblin", "You hit Helios").
static const char *the(const MonsterType *type)
{
  return isupper((unsigned char)type->name[0]) ? "" : "the ";
}

static bool attack_hits(void)
{
  return rand() % 100 < HIT_CHANCE;
}

static int damage_roll(int most)
{
  return 1 + rand() % most;
}

void player_attack(int16_t id)
{
  Monster *m = &game.level->monsters[id];
  const MonsterType *type = &monster_types[m->type];

  if (!attack_hits())
    message("You miss %s%s.", the(type), type->name);
  else
  {
    m->hp -= damage_roll(PLAYER_DAMAGE);

    if (m->hp > 0)
      message("You hit %s%s.", the(type), type->name);
    else
    {
      message("You kill %s%s!", the(type), type->name);
      monster_kill(game.level, id);
    }
  }

  end_turn();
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

    if (!attack_hits())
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
  }
}

bool hostile_next_to_player(void)
{
  for (int16_t i = 0; i < MAX_MONSTERS; i++)
    if (monster_next_to(game.level, i, game.player.x, game.player.y))
      return true;

  return false;
}
