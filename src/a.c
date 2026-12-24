#include <a.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

Game game;

// Killer bees, orc shamans, yellow lights, stalkers, titans and red nagas
// added to level 1 on a debug start.
#define DEBUG_BEES 1
#define DEBUG_SHAMANS 1
#define DEBUG_LIGHTS 1
#define DEBUG_STALKERS 15
#define DEBUG_TITANS 5
#define DEBUG_NAGAS 5

static void new_game(bool debug_start);

int main(int argc, char **argv)
{
  // -d: debug start, with one of each amulet already in the pack and
  // killer bees on level 1.
  bool debug_start = false;
  // -e [file]: open the map editor instead of the game, on that map file
  // if one is given.
  bool edit = false;
  const char *edit_path = NULL;

  for (int i = 1; i < argc; i++)
  {
    if (strcmp(argv[i], "-d") == 0)
      debug_start = true;
    else if (strcmp(argv[i], "-e") == 0)
    {
      edit = true;

      if (i + 1 < argc && argv[i + 1][0] != '-')
        edit_path = argv[++i];
    }
    else
    {
      fprintf(stderr, "usage: %s [-d] [-e [map file]]\n", argv[0]);
      return 1;
    }
  }

  srand((unsigned)time(NULL));

  if (edit)
  {
    curses_setup();
    run_editor(edit_path);
    close_game();
    return 0;
  }

  // Before curses starts, so an error can be printed plainly.
  char err[256];
  LoadResult loaded = game_load(SAVE_PATH, err, sizeof err);

  if (loaded == LOAD_FAILED)
  {
    fprintf(stderr, "%s\n", err);
    return 1;
  }

  curses_setup();

  if (loaded == LOAD_OK)
  {
    // A save is used once: the game goes on from it, and dying or quitting
    // later can't be undone by loading it again.
    remove(SAVE_PATH);
    message("Welcome back. Press ? for help.");
  }
  else
    new_game(debug_start);

  game_loop();

  close_game();

  return 0;
}

// Set up a new game on level 1. With debug_start, the player starts with
// one of each amulet in the pack.
static void new_game(bool debug_start)
{
  // Depth 0 is "above" the dungeon, so going to level 1 counts as going
  // down and puts the player on its start spot.
  init_player(&game.player, 0, 0);

  if (debug_start)
  {
    static const uint8_t amulets[] = {
      I_FETISH_HEALTH, I_AMULET_ESP, I_AMULET_LIFE
    };

    for (size_t i = 0; i < sizeof amulets / sizeof amulets[0]; i++)
      game.player.pack[i] = (Item){
        .used = true, .type = amulets[i], .count = 1, .next = NONE
      };
  }

  game.depth = 0;
  go_to_level(1);
  monster_spawn_in_room(game.level, M_HELIOS);

  // Debug start: extra killer bees, orc shamans, yellow lights, stalkers,
  // titans and red nagas on level 1, in random rooms, for trying out
  // poison, stun, blindness, invisibility, summoning and fire breath.
  if (debug_start)
  {
    for (int i = 0; i < DEBUG_BEES; i++)
      monster_spawn_in_room(game.level, M_KILLER_BEE);

    for (int i = 0; i < DEBUG_SHAMANS; i++)
      monster_spawn_in_room(game.level, M_ORC_SHAMAN);

    for (int i = 0; i < DEBUG_LIGHTS; i++)
      monster_spawn_in_room(game.level, M_YELLOW_LIGHT);

    for (int i = 0; i < DEBUG_STALKERS; i++)
      monster_spawn_in_room(game.level, M_STALKER);

    // Placed by hand, so min_depth doesn't stop these two.
    for (int i = 0; i < DEBUG_TITANS; i++)
      monster_spawn_in_room(game.level, M_TITAN);

    for (int i = 0; i < DEBUG_NAGAS; i++)
      monster_spawn_in_room(game.level, M_RED_NAGA);
  }

  // Helios may already be in view; the first draw should show him.
  update_view();
  message("Press ? for help.");
}
