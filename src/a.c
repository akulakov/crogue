#include <a.h>

Entity* player;
Tile** map;

const int MAP_HEIGHT = 25;
const int MAP_WIDTH = 100;

int main(void)
{
  cursesSetup();

  Position start_pos = { 10, 20 };
  player = createPlayer(start_pos);

  gameLoop();

  closeGame();

  return 0;
}
