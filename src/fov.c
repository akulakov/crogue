// Field of view by symmetric shadowcasting, after Albert Ford's
// "Symmetric Shadowcasting" (2021). The map is split into four
// quadrants (north, east, south, west) around the viewer. Each quadrant is
// scanned row by row outward, keeping the range of slopes that is still
// unblocked. Floor tiles are lit only if their centre lies inside that
// range, which makes the result symmetric: if A can see B, B can see A.
// Walls are lit whenever the range touches them, so room edges show fully.

#include <game.h>

// A slope as an exact fraction, num / den, with den > 0. Measured as
// column / row-depth within a quadrant.
typedef struct
{
  int num;
  int den;
} Slope;

typedef struct
{
  Level *lv;
  int    ox;        // viewer position
  int    oy;
  int    quadrant;  // 0 north, 1 east, 2 south, 3 west
  int    radius;
} Fov;

// Division rounding toward negative infinity; b must be positive.
static int floor_div(int a, int b)
{
  int q = a / b;

  if (a % b != 0 && a < 0)
    q--;

  return q;
}

// Division rounding toward positive infinity; b must be positive.
static int ceil_div(int a, int b)
{
  return -floor_div(-a, b);
}

// Map (depth, col) in the current quadrant to map coordinates.
static void to_map(const Fov *f, int depth, int col, int *x, int *y)
{
  switch (f->quadrant)
  {
    case 0:  *x = f->ox + col;   *y = f->oy - depth; break;
    case 1:  *x = f->ox + depth; *y = f->oy + col;   break;
    case 2:  *x = f->ox + col;   *y = f->oy + depth; break;
    default: *x = f->ox - depth; *y = f->oy + col;   break;
  }
}

// Walls block sight; so does anything off the map.
static bool blocks(const Fov *f, int depth, int col)
{
  int x, y;
  to_map(f, depth, col, &x, &y);

  if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
    return true;

  return f->lv->tiles[y][x].terrain == T_WALL;
}

// Mark a tile seen, unless it's outside the round view radius. Adding
// radius to radius^2 makes the edge of the circle look less spiky.
static void reveal(const Fov *f, int depth, int col)
{
  if (depth * depth + col * col > f->radius * f->radius + f->radius)
    return;

  int x, y;
  to_map(f, depth, col, &x, &y);

  if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
    return;

  Tile *t = &f->lv->tiles[y][x];
  t->visible = true;
  t->explored = true;
}

// Slope from the viewer to the near-left edge of tile (depth, col).
static Slope edge_slope(int depth, int col)
{
  return (Slope){ 2 * col - 1, 2 * depth };
}

// Scan one row of the quadrant, between the start and end slopes, then
// carry on outward through each unblocked stretch of it.
static void scan(const Fov *f, int depth, Slope start, Slope end)
{
  if (depth > f->radius)
    return;

  // Columns whose centres the slopes cross, with ties rounded inward:
  // round(depth * start) up and round(depth * end) down.
  int min_col = floor_div(2 * depth * start.num + start.den, 2 * start.den);
  int max_col = ceil_div(2 * depth * end.num - end.den, 2 * end.den);

  bool have_prev = false;
  bool prev_wall = false;

  for (int col = min_col; col <= max_col; col++)
  {
    bool wall = blocks(f, depth, col);

    // Tile centre within [start, end]: col / depth between the slopes.
    bool centre_in_view = col * start.den >= depth * start.num &&
                          col * end.den <= depth * end.num;

    if (wall || centre_in_view)
      reveal(f, depth, col);

    // Wall then floor: the view on the next row starts here.
    if (have_prev && prev_wall && !wall)
      start = edge_slope(depth, col);

    // Floor then wall: the stretch of floor before this wall continues
    // to the next row, ending at this wall's edge.
    if (have_prev && !prev_wall && wall)
      scan(f, depth + 1, start, edge_slope(depth, col));

    have_prev = true;
    prev_wall = wall;
  }

  // The row ended on floor, so that last stretch continues outward too.
  if (have_prev && !prev_wall)
    scan(f, depth + 1, start, end);
}

void level_update_fov(Level *lv, int px, int py, int radius)
{
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      lv->tiles[y][x].visible = false;

  if (px >= 0 && px < MAP_W && py >= 0 && py < MAP_H)
  {
    lv->tiles[py][px].visible = true;
    lv->tiles[py][px].explored = true;
  }

  for (int q = 0; q < 4; q++)
  {
    Fov f = { .lv = lv, .ox = px, .oy = py, .quadrant = q, .radius = radius };
    scan(&f, 1, (Slope){ -1, 1 }, (Slope){ 1, 1 });
  }
}
