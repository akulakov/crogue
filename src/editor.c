// The map editor, started with -e. It opens a map file, or a random level
// if there's none yet, which can then be changed with a brush (one tile at
// a time, or painting as the cursor moves), a room tool and a corridor
// tool, and its rooms can be moved around. Maps are saved as text files;
// see mapfile.c.

#include <a.h>

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

// Depth the random maps are made for: a middle one, so a map gets both an
// up and a down staircase.
#define EDIT_DEPTH 2

// Tiles the cursor moves with a capital direction key.
#define BIG_STEP 8

#define KEY_ESCAPE 27

// Longest map file path that can be typed in.
#define PATH_LEN 128

// The message line, where file names are typed in.
#define PROMPT_ROW (VIEW_H + 1)

// Most tiles on an L-shaped corridor: across the map and down it.
#define PATH_MAX_LEN (MAP_W + MAP_H)

// A tool waiting for its second point.
typedef enum
{
  PENDING_NONE,
  PENDING_ROOM,
  PENDING_CORRIDOR
} Pending;

static Level lv;              // the map being edited
static int cur_x, cur_y;      // the cursor
static uint8_t brush = T_FLOOR;
static bool pen_down;         // paint every tile the cursor moves over
static Pending pending = PENDING_NONE;
static int mark_x, mark_y;    // first point of the pending room or corridor
static bool vertical_first;   // pending corridor goes up or down first
static char map_path[PATH_LEN] = "map.txt";   // file to save to
static bool changed;          // edited since last saved, opened or made

static const char *const terrain_names[] = {
  [T_WALL]        = "wall",
  [T_FLOOR]       = "floor",
  [T_CORRIDOR]    = "corridor",
  [T_DOOR]        = "door",
  [T_STAIRS_UP]   = "up stairs",
  [T_STAIRS_DOWN] = "down stairs",
  [T_SHALLOW]     = "shallow water",
  [T_DEEP]        = "deep water",
};

// ---- Changing the map ----

// The editor shows the whole map, all of it lit.
static void show_all(void)
{
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      lv.tiles[y][x].explored = lv.tiles[y][x].visible = true;
}

// Make a new random map.
static void new_map(void)
{
  level_init(&lv, EDIT_DEPTH);
  show_all();
  changed = false;
}

// Open the map file at path, keeping the current map if that fails.
// Returns false, with the reason on the message line, if it does.
static bool open_map(const char *path)
{
  char err[VIEW_W + 1];

  if (!map_load(&lv, path, err, sizeof err))
  {
    message("%s", err);
    return false;
  }

  show_all();
  snprintf(map_path, sizeof map_path, "%s", path);
  changed = false;
  pending = PENDING_NONE;
  return true;
}


// Set one tile's terrain, keeping the level's stair positions right: a
// level has at most one of each staircase, so putting one down turns the
// old one into floor, and covering one forgets it.
static void set_terrain(int x, int y, uint8_t t)
{
  Tile *tile = &lv.tiles[y][x];

  changed = true;

  if (tile->terrain == T_STAIRS_UP)
    lv.up_x = lv.up_y = NONE;
  else if (tile->terrain == T_STAIRS_DOWN)
    lv.down_x = lv.down_y = NONE;

  if (t == T_STAIRS_UP)
  {
    if (lv.up_x != NONE)
      lv.tiles[lv.up_y][lv.up_x].terrain = T_FLOOR;

    lv.up_x = x;
    lv.up_y = y;
  }
  else if (t == T_STAIRS_DOWN)
  {
    if (lv.down_x != NONE)
      lv.tiles[lv.down_y][lv.down_x].terrain = T_FLOOR;

    lv.down_x = x;
    lv.down_y = y;
  }

  tile->terrain = t;
}

// Inside the map's outer wall, which the editor never changes.
static bool in_inner_map(int x, int y)
{
  return x > 0 && x < MAP_W - 1 && y > 0 && y < MAP_H - 1;
}

static bool is_room_inside(uint8_t t)
{
  return t == T_FLOOR || t == T_STAIRS_UP || t == T_STAIRS_DOWN ||
         is_water(t);
}

static bool is_corridor(uint8_t t)
{
  return t == T_CORRIDOR;
}

static bool in_map(int x, int y)
{
  return x >= 0 && x < MAP_W && y >= 0 && y < MAP_H;
}

// Mark in `out` every tile reachable from (x, y) by steps up, down, left
// or right over tiles whose terrain `match` accepts. (x, y) itself must
// match.
static void flood_fill(int x, int y, bool (*match)(uint8_t),
                       bool out[MAP_H][MAP_W])
{
  static const int dx[4] = { 0, 0, -1, 1 };
  static const int dy[4] = { -1, 1, 0, 0 };
  int stack_x[MAP_W * MAP_H], stack_y[MAP_W * MAP_H];
  int top = 0;

  memset(out, 0, sizeof(bool) * MAP_W * MAP_H);
  out[y][x] = true;
  stack_x[top] = x;
  stack_y[top++] = y;

  while (top > 0)
  {
    top--;
    x = stack_x[top];
    y = stack_y[top];

    for (int d = 0; d < 4; d++)
    {
      int nx = x + dx[d];
      int ny = y + dy[d];

      if (in_map(nx, ny) && !out[ny][nx] && match(lv.tiles[ny][nx].terrain))
      {
        out[ny][nx] = true;
        stack_x[top] = nx;
        stack_y[top++] = ny;
      }
    }
  }
}

// True if a corridor is directly up, down, left or right of (x, y).
static bool touches_corridor(int x, int y)
{
  return (in_map(x, y - 1) && lv.tiles[y - 1][x].terrain == T_CORRIDOR) ||
         (in_map(x, y + 1) && lv.tiles[y + 1][x].terrain == T_CORRIDOR) ||
         (in_map(x - 1, y) && lv.tiles[y][x - 1].terrain == T_CORRIDOR) ||
         (in_map(x + 1, y) && lv.tiles[y][x + 1].terrain == T_CORRIDOR);
}

// 'x': delete the corridor under the cursor. Every corridor tile joined
// to it, up, down, left or right, becomes rock, so a network of
// corridors that branch and meet goes all at once. Doors it led to
// become wall, unless another corridor still reaches them.
static void delete_corridor(void)
{
  if (lv.tiles[cur_y][cur_x].terrain != T_CORRIDOR)
  {
    message("Put the cursor on a corridor to delete it.");
    return;
  }

  bool gone[MAP_H][MAP_W];

  flood_fill(cur_x, cur_y, is_corridor, gone);

  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      if (gone[y][x])
        set_terrain(x, y, T_WALL);

  // Only doors next to the deleted tiles can have lost their corridor.
  for (int y = 0; y < MAP_H; y++)
  {
    for (int x = 0; x < MAP_W; x++)
    {
      if (lv.tiles[y][x].terrain != T_DOOR || touches_corridor(x, y))
        continue;

      bool was_used = (in_map(x, y - 1) && gone[y - 1][x]) ||
                      (in_map(x, y + 1) && gone[y + 1][x]) ||
                      (in_map(x - 1, y) && gone[y][x - 1]) ||
                      (in_map(x + 1, y) && gone[y][x + 1]);

      if (was_used)
        set_terrain(x, y, T_WALL);
    }
  }
}

// Sort two coordinates so *lo <= *hi.
static void order(int *lo, int *hi)
{
  if (*lo > *hi)
  {
    int t = *lo;
    *lo = *hi;
    *hi = t;
  }
}

// Make a room whose walls run along the rectangle with corners (x1, y1)
// and (x2, y2): wall around the edge, floor inside. Stairs inside are
// kept. A corridor crossing the new wall becomes a door, so it still
// leads in; doors already there stay.
static void make_room(int x1, int y1, int x2, int y2)
{
  order(&x1, &x2);
  order(&y1, &y2);

  if (x2 - x1 < 2 || y2 - y1 < 2)
  {
    message("Too small: a room needs floor inside its walls.");
    return;
  }

  for (int y = y1; y <= y2; y++)
  {
    for (int x = x1; x <= x2; x++)
    {
      uint8_t t = lv.tiles[y][x].terrain;
      bool edge = x == x1 || x == x2 || y == y1 || y == y2;

      if (edge)
      {
        if (t == T_CORRIDOR)
          set_terrain(x, y, T_DOOR);
        else if (t != T_DOOR)
          set_terrain(x, y, T_WALL);
      }
      else if (t != T_STAIRS_UP && t != T_STAIRS_DOWN)
        set_terrain(x, y, T_FLOOR);
    }
  }
}

// The tiles of an L-shaped path from (x1, y1) to (x2, y2), both ends
// included: along x first and then y, or the other way round. Returns how
// many there are.
static int corridor_path(int x1, int y1, int x2, int y2, bool y_first,
                         int xs[PATH_MAX_LEN], int ys[PATH_MAX_LEN])
{
  int n = 0;
  int x = x1;
  int y = y1;

  xs[n] = x;
  ys[n++] = y;

  for (int leg = 0; leg < 2; leg++)
  {
    bool along_y = (leg == 0) == y_first;

    while (along_y ? y != y2 : x != x2)
    {
      if (along_y)
        y += y2 > y ? 1 : -1;
      else
        x += x2 > x ? 1 : -1;

      xs[n] = x;
      ys[n++] = y;
    }
  }

  return n;
}

// Dig an L-shaped corridor from the mark to the cursor. Only wall is dug;
// rooms and other passages it crosses stay as they are. A wall tile the
// path enters a room from, or leaves one by, becomes a door.
static void dig_corridor(void)
{
  int xs[PATH_MAX_LEN], ys[PATH_MAX_LEN];
  uint8_t before[PATH_MAX_LEN];
  int n = corridor_path(mark_x, mark_y, cur_x, cur_y, vertical_first, xs, ys);

  // Look at the terrain as it was, so new doors don't depend on the order
  // the path is dug in.
  for (int i = 0; i < n; i++)
    before[i] = lv.tiles[ys[i]][xs[i]].terrain;

  for (int i = 0; i < n; i++)
  {
    if (before[i] != T_WALL)
      continue;

    bool at_room = (i > 0 && is_room_inside(before[i - 1])) ||
                   (i < n - 1 && is_room_inside(before[i + 1]));

    set_terrain(xs[i], ys[i], at_room ? T_DOOR : T_CORRIDOR);
  }
}

// ---- Cursor ----

// Turn a direction key into a step, with capitals moving BIG_STEP tiles.
// Returns false for any other key.
static bool editor_direction(int key, int *dx, int *dy, int *steps)
{
  static const char keys[] = "hjklyubn";
  static const int kdx[] = { -1, 0, 0, 1, -1, 1, -1, 1 };
  static const int kdy[] = { 0, 1, -1, 0, -1, -1, 1, 1 };

  if (key <= 0 || key > 127)
    return false;

  const char *k = strchr(keys, tolower(key));

  if (k == NULL || *k == '\0')
    return false;

  *dx = kdx[k - keys];
  *dy = kdy[k - keys];
  *steps = isupper(key) ? BIG_STEP : 1;
  return true;
}

// Move the cursor one tile at a time, stopping at the outer wall and
// painting each tile reached while the pen is down.
static void move_cursor(int dx, int dy, int steps)
{
  for (int i = 0; i < steps; i++)
  {
    if (!in_inner_map(cur_x + dx, cur_y + dy))
      return;

    cur_x += dx;
    cur_y += dy;

    if (pen_down)
      set_terrain(cur_x, cur_y, brush);
  }
}

// ---- Moving a room ----

// While a room is being moved: the map as it was before the move, the
// tiles that move (the room's floor, walls and doors), the
// bounds of those tiles, and how far they have moved so far.
static bool moving;
static Level before_move;
static bool in_moved[MAP_H][MAP_W];
static int moved_min_x, moved_max_x, moved_min_y, moved_max_y;
static int move_dx, move_dy;

// 'm': pick up the room under the cursor. Its floor is every room floor
// (or stairs) tile reachable from the cursor without crossing anything
// else; its walls and doors are the wall and door tiles touching that
// floor, diagonals included.
static void start_move(void)
{
  if (!is_room_inside(lv.tiles[cur_y][cur_x].terrain))
  {
    message("Put the cursor on a room's floor to move the room.");
    return;
  }

  bool floor[MAP_H][MAP_W];

  flood_fill(cur_x, cur_y, is_room_inside, floor);

  moved_min_x = MAP_W;
  moved_min_y = MAP_H;
  moved_max_x = moved_max_y = -1;

  for (int y = 0; y < MAP_H; y++)
  {
    for (int x = 0; x < MAP_W; x++)
    {
      uint8_t t = lv.tiles[y][x].terrain;

      in_moved[y][x] = floor[y][x];

      // A wall or door next to the floor belongs to the room.
      if (t == T_WALL || t == T_DOOR)
        for (int ny = y - 1; ny <= y + 1; ny++)
          for (int nx = x - 1; nx <= x + 1; nx++)
            if (in_map(nx, ny) && floor[ny][nx])
              in_moved[y][x] = true;

      if (in_moved[y][x])
      {
        if (x < moved_min_x) moved_min_x = x;
        if (x > moved_max_x) moved_max_x = x;
        if (y < moved_min_y) moved_min_y = y;
        if (y > moved_max_y) moved_max_y = y;
      }
    }
  }

  before_move = lv;
  move_dx = move_dy = 0;
  moving = true;
  pending = PENDING_NONE;
}

// Rebuild the map from before the move with the room shifted by
// (move_dx, move_dy): its old tiles become rock, then it is stamped over
// whatever is at the new spot.
static void apply_move(void)
{
  lv = before_move;

  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      if (in_moved[y][x])
        set_terrain(x, y, T_WALL);

  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      if (in_moved[y][x])
        set_terrain(x + move_dx, y + move_dy, before_move.tiles[y][x].terrain);
}

// A key while moving a room: a direction moves it (the cursor goes with
// it) as far as the map edge allows; Enter or m puts it down; Esc puts it
// back where it was. Other keys do nothing.
static void move_key(int key)
{
  int dx, dy, steps;

  if (editor_direction(key, &dx, &dy, &steps))
  {
    for (int i = 0; i < steps; i++)
    {
      if (moved_min_x + move_dx + dx < 0 || moved_max_x + move_dx + dx >= MAP_W ||
          moved_min_y + move_dy + dy < 0 || moved_max_y + move_dy + dy >= MAP_H)
        break;

      move_dx += dx;
      move_dy += dy;
      cur_x += dx;
      cur_y += dy;
    }

    apply_move();
  }
  else if (key == '\n' || key == '\r' || key == KEY_ENTER || key == 'm')
    moving = false;
  else if (key == KEY_ESCAPE)
  {
    lv = before_move;
    cur_x -= move_dx;
    cur_y -= move_dy;
    moving = false;
  }
}

// ---- Screen ----

// Top left map tile of the quarter on screen: the one holding the cursor.
static int view_left, view_top;

// Show map tile (x, y) in reverse, if it's on screen.
static void highlight(int x, int y, attr_t attr)
{
  if (x >= view_left && x < view_left + VIEW_W &&
      y >= view_top && y < view_top + VIEW_H)
    mvchgat(y - view_top, x - view_left, 1, attr, 0, NULL);
}

// Show where the pending room's walls or corridor will go.
static void draw_preview(void)
{
  if (pending == PENDING_ROOM)
  {
    int x1 = mark_x, x2 = cur_x, y1 = mark_y, y2 = cur_y;

    order(&x1, &x2);
    order(&y1, &y2);

    for (int y = y1; y <= y2; y++)
      for (int x = x1; x <= x2; x++)
        if (x == x1 || x == x2 || y == y1 || y == y2)
          highlight(x, y, A_REVERSE);
  }
  else if (pending == PENDING_CORRIDOR)
  {
    int xs[PATH_MAX_LEN], ys[PATH_MAX_LEN];
    int n = corridor_path(mark_x, mark_y, cur_x, cur_y, vertical_first,
                          xs, ys);

    for (int i = 0; i < n; i++)
      highlight(xs[i], ys[i], A_REVERSE);
  }
}

// The quarter of the map holding the cursor, like the game's flip-screen
// view, then the status line under it. While the pen is down the status
// line is a full-width green bar, so painting mode can't be missed.
static void draw_editor(void)
{
  view_origin(cur_x, cur_y, &view_left, &view_top);
  draw_level(&lv, view_left, view_top);
  draw_preview();
  // Drawn last, so the cursor stands out from a preview: bold as well.
  highlight(cur_x, cur_y, A_REVERSE | A_BOLD);

  const char *tool = moving ? "  Moving room: Enter to place, Esc to cancel"
                   : pending == PENDING_ROOM     ? "  Room: r to finish"
                   : pending == PENDING_CORRIDOR ? "  Corridor: c to finish"
                   : "";
  char status[VIEW_W + 1];

  snprintf(status, sizeof status, "Editor  Brush: %s  Pen: %s  (%d,%d)%s",
           terrain_names[brush], pen_down ? "DOWN" : "up", cur_x, cur_y, tool);

  if (pen_down)
    attron(COLOR_PAIR(PAIR_PEN) | A_BOLD);

  // Padded to the full width, so the green bar spans the screen.
  mvprintw(VIEW_H, 0, "%-*s", VIEW_W, status);

  if (pen_down)
    attroff(COLOR_PAIR(PAIR_PEN) | A_BOLD);

  draw_message();
}

// Ask a yes/no question on the message line. Only y counts as yes.
static bool confirm(const char *question)
{
  message("%s (y/n)", question);
  erase();
  draw_editor();
  refresh();
  clear_message();
  return getch() == 'y';
}

// '?': list the editor's keys, then wait for any key.
static void show_editor_help(void)
{
  static const char *const lines[] = {
    "Map editor",
    "",
    "  y k u     move the cursor; capitals move 8 tiles",
    "  h   l",
    "  b j n",
    "",
    "  # . , ~ = brush: wall, floor, corridor, shallow or deep water",
    "  < >       brush: up stairs, down stairs (one of each per map)",
    "  space     paint the tile under the cursor",
    "  p         pen down/up: paint every tile the cursor moves over;",
    "            the status line turns green while the pen is down",
    "  +         put a door on the tile under the cursor",
    "",
    "  r         room: press at one corner, then at the opposite one",
    "  c         corridor: press at the start, then at the end",
    "  f         flip which way a corridor goes first",
    "  x         delete the corridor under the cursor, and doors that",
    "            only it used",
    "  Esc       cancel a room or corridor",
    "  m         move the room under the cursor with the move keys;",
    "            Enter or m puts it down, Esc puts it back",
    "",
    "  G         replace the map with a new random one",
    "  S         save the map to a file",
    "  O         open a map file",
    "  ?         this help",
    "  q         quit",
    "",
    "Press any key to return."
  };

  erase();

  for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++)
    mvaddstr(i, 0, lines[i]);

  refresh();
  getch();
}

// ---- Files ----

// Ask for a file path on the message line, starting from the current
// one, which can be edited with Backspace. Enter accepts it; Esc cancels,
// returning false.
static bool ask_path(const char *prompt, char out[PATH_LEN])
{
  char buf[PATH_LEN];
  size_t len;

  snprintf(buf, sizeof buf, "%s", map_path);
  len = strlen(buf);
  curs_set(1);

  for (;;)
  {
    erase();
    draw_editor();
    mvprintw(PROMPT_ROW, 0, "%s %s", prompt, buf);
    clrtoeol();
    refresh();

    int key = getch();

    if (key == KEY_ESCAPE)
    {
      curs_set(0);
      return false;
    }

    if ((key == '\n' || key == '\r' || key == KEY_ENTER) && len > 0)
      break;

    if (key == KEY_BACKSPACE || key == 127 || key == 8)
    {
      if (len > 0)
        buf[--len] = '\0';
    }
    else if (key >= ' ' && key < 127 && len < sizeof buf - 1)
    {
      buf[len++] = (char)key;
      buf[len] = '\0';
    }
  }

  curs_set(0);
  memcpy(out, buf, PATH_LEN);
  return true;
}

// 'S': save the map, asking where.
static void save_map(void)
{
  char path[PATH_LEN];
  char err[VIEW_W + 1];

  if (!ask_path("Save to:", path))
    return;

  if (!map_save(&lv, path, err, sizeof err))
  {
    message("%s", err);
    return;
  }

  snprintf(map_path, sizeof map_path, "%s", path);
  changed = false;
  message("Saved %s.", path);
}

// 'O': open another map, asking which.
static void ask_open_map(void)
{
  char path[PATH_LEN];

  if (changed && !confirm("Open another map? Unsaved changes will be lost."))
    return;

  if (ask_path("Open:", path) && open_map(path))
    message("Opened %s.", path);
}

// ---- Keys ----

// Start a room or corridor at the cursor, or finish one already started.
static void use_tool(Pending tool)
{
  if (pending != tool)
  {
    pending = tool;
    mark_x = cur_x;
    mark_y = cur_y;
    vertical_first = false;
    return;
  }

  if (tool == PENDING_ROOM)
    make_room(mark_x, mark_y, cur_x, cur_y);
  else
    dig_corridor();

  pending = PENDING_NONE;
}

// Handle one key. Returns false when the editor should close.
static bool editor_key(int key)
{
  int dx, dy, steps;

  if (moving)
  {
    move_key(key);
    return true;
  }

  if (editor_direction(key, &dx, &dy, &steps))
  {
    move_cursor(dx, dy, steps);
    return true;
  }

  switch (key)
  {
    case '#': brush = T_WALL;        break;
    case '.': brush = T_FLOOR;       break;
    case ',': brush = T_CORRIDOR;    break;
    case '<': brush = T_STAIRS_UP;   break;
    case '>': brush = T_STAIRS_DOWN; break;
    case '~': brush = T_SHALLOW;     break;
    case '=': brush = T_DEEP;        break;

    case ' ':
      set_terrain(cur_x, cur_y, brush);
      break;

    case '+':
      set_terrain(cur_x, cur_y, T_DOOR);
      break;

    case 'x':
      delete_corridor();
      break;

    case 'p':
      pen_down = !pen_down;

      if (pen_down)
        set_terrain(cur_x, cur_y, brush);
      break;

    case 'r':
      use_tool(PENDING_ROOM);
      break;

    case 'c':
      use_tool(PENDING_CORRIDOR);
      break;

    case 'f':
      if (pending == PENDING_CORRIDOR)
        vertical_first = !vertical_first;
      break;

    case KEY_ESCAPE:
      pending = PENDING_NONE;
      break;

    case 'm':
      start_move();
      break;

    case 'G':
      // if (confirm("Replace this map with a new random one?"))
      new_map();
      break;

    case 'S':
      save_map();
      break;

    case 'O':
      ask_open_map();
      break;

    case '?':
      show_editor_help();
      break;

    case 'q':
      return changed && !confirm("Quit without saving your changes?");
  }

  return true;
}

void run_editor(const char *path)
{
  // Esc cancels a tool; don't wait the default second for it.
  set_escdelay(25);

  // In the middle of the top left quarter.
  cur_x = VIEW_W / 2;
  cur_y = VIEW_H / 2;
  new_map();

  if (path == NULL)
    message("Map editor. Press ? for help.");
  else
  {
    // A file that isn't there yet is a new map to be saved there.
    FILE *f = fopen(path, "r");

    if (f == NULL && errno == ENOENT)
    {
      snprintf(map_path, sizeof map_path, "%s", path);
      message("New map: S saves it to %s. Press ? for help.", path);
    }
    else
    {
      if (f != NULL)
        fclose(f);

      if (open_map(path))
        message("Opened %s. Press ? for help.", path);
    }
  }

  for (;;)
  {
    erase();
    draw_editor();
    refresh();

    int key = getch();

    clear_message();

    if (!editor_key(key))
      break;
  }
}
