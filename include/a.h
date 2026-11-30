#ifndef ROGUE_H
#define ROGUE_H

#include <ncurses.h>
#include <stdlib.h>

typedef struct
{
  int y;
  int x;
} Position;

typedef struct
{
  Position pos;
  char ch;
} Entity;

typedef struct
{
  char ch;
  bool walkable;
} Tile;

// player.c functions
Entity* createPlayer(Position start_pos);
void handleInput(int input);

void cursesSetup(void);
void gameLoop(void);
void closeGame(void);

// externs
extern Entity* player;

extern const int MAP_HEIGHT;
extern const int MAP_WIDTH;
extern Tile** map;

#endif
