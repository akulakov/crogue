#include <a.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

Game game;

int main(int argc, char **argv)
{
  // -d: debug start, with a fetish of health already in the pack.
  bool debug_start = false;
  // -e: open the map editor instead of the game.
  bool edit = false;

  for (int i = 1; i < argc; i++)
  {
    if (strcmp(argv[i], "-d") == 0)
      debug_start = true;
    else if (strcmp(argv[i], "-e") == 0)
      edit = true;
    else
    {
      fprintf(stderr, "usage: %s [-d] [-e]\n", argv[0]);
      return 1;
    }
  }

  srand((unsigned)time(NULL));
  curses_setup();

  if (edit)
  {
    run_editor();
    close_game();
    return 0;
  }

  // Depth 0 is "above" the dungeon, so going to level 1 counts as going
  // down and puts the player on its start spot.
  init_player(&game.player, 0, 0);

  if (debug_start)
    game.player.pack[0] = (Item){
      .used = true, .type = I_FETISH_HEALTH, .count = 1, .next = NONE
    };

  game.depth = 0;
  go_to_level(1);
  monster_spawn_in_room(game.level, M_HELIOS);
  // Helios may already be in view; the first draw should show him.
  level_update_fov(game.level, game.player.x, game.player.y, FOV_RADIUS);
  message("Press ? for help.");

  game_loop();

  close_game();

  return 0;
}
