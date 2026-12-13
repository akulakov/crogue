#include <a.h>

#include <locale.h>
#include <stdarg.h>
#include <string.h>

// Row of the message line, under the status line.
#define MESSAGE_ROW (VIEW_H + 1)

// The 2x2 quarter indicator at the right end of the status and message
// lines, in a green frame so it doesn't look like part of the map. The
// frame's top covers the bottom right corner of the map's last row; its
// bottom is on the screen's last row, which is otherwise unused.
#define QUARTERS_W (MAP_W / VIEW_W)
#define QUARTERS_H (MAP_H / VIEW_H)
#define FRAME_LEFT (VIEW_W - QUARTERS_W - 2)
#define FRAME_TOP (VIEW_H - 1)
#define QUARTERS_COL (FRAME_LEFT + 1)

// Longest message, leaving a gap before the frame.
#define MESSAGE_W (FRAME_LEFT - 1)

// The current message, shown until the next key.
static char message_text[MESSAGE_W + 1];

void message(const char *fmt, ...)
{
  size_t len = strlen(message_text);

  // After an earlier message, leave two spaces and add this one.
  if (len > 0 && len + 2 < sizeof message_text)
  {
    strcpy(message_text + len, "  ");
    len += 2;
  }

  va_list args;

  va_start(args, fmt);
  vsnprintf(message_text + len, sizeof message_text - len, fmt, args);
  va_end(args);
}

void clear_message(void)
{
  message_text[0] = '\0';
}

bool message_shown(void)
{
  return message_text[0] != '\0';
}

// Attributes for tiles in view; set up in curses_setup. lit_pair is the
// same colour as a pair number, for wide characters.
static chtype lit_attr = A_NORMAL;
static short lit_pair = 0;

void curses_setup(void)
{
  // Use the terminal's character set, so the level map's block
  // characters come out as themselves.
  setlocale(LC_ALL, "");
  initscr();
  noecho();
  curs_set(0);

  if (has_colors())
  {
    start_color();
    use_default_colors();   // lets -1 mean "terminal's own background"

    // 229 is pale yellow (#ffffaf) in the 256-colour palette.
    init_pair(PAIR_LIT, 229, -1);
    lit_attr = COLOR_PAIR(PAIR_LIT);
    lit_pair = PAIR_LIT;
    init_pair(PAIR_PEN, COLOR_BLACK, COLOR_GREEN);
    init_pair(PAIR_FRAME, COLOR_GREEN, -1);
    init_pair(PAIR_POISON, COLOR_GREEN, -1);
  }
}

static char terrain_glyph(uint8_t terrain)
{
  switch (terrain)
  {
    case T_WALL:        return '#';
    case T_FLOOR:       return '.';
    case T_CORRIDOR:    return '.';
    case T_DOOR:        return '+';
    case T_STAIRS_UP:   return '<';
    case T_STAIRS_DOWN: return '>';
    default:            return '?';
  }
}

// True if any of the 8 squares around (x, y) is inside a room: anything
// other than wall or corridor.
static bool next_to_room(const Level *lv, int x, int y)
{
  for (int dy = -1; dy <= 1; dy++)
  {
    for (int dx = -1; dx <= 1; dx++)
    {
      int nx = x + dx;
      int ny = y + dy;

      if (nx < 0 || nx >= MAP_W || ny < 0 || ny >= MAP_H)
        continue;

      uint8_t t = lv->tiles[ny][nx].terrain;

      if (t != T_WALL && t != T_CORRIDOR && t != T_DOOR)
        return true;
    }
  }

  return false;
}


// A wall that gets drawn: one that borders a room. Walls that only border
// corridors or rock are left blank. Out of bounds counts as not drawn.
static bool shown_wall(const Level *lv, int x, int y)
{
  return x >= 0 && x < MAP_W && y >= 0 && y < MAP_H &&
         lv->tiles[y][x].terrain == T_WALL && next_to_room(lv, x, y);
}

enum { LINK_UP = 1, LINK_DOWN = 2, LINK_LEFT = 4, LINK_RIGHT = 8 };

// A shown wall the player has seen, so lines don't hint at unexplored
// walls.
static bool known_wall(const Level *lv, int x, int y)
{
  return shown_wall(lv, x, y) && lv->tiles[y][x].explored;
}

// Box-drawing piece for a shown wall, joining it to the known walls
// directly above, below, left and right of it.
static chtype wall_glyph(const Level *lv, int x, int y)
{
  int links = 0;

  if (known_wall(lv, x, y - 1)) links |= LINK_UP;
  if (known_wall(lv, x, y + 1)) links |= LINK_DOWN;
  if (known_wall(lv, x - 1, y)) links |= LINK_LEFT;
  if (known_wall(lv, x + 1, y)) links |= LINK_RIGHT;

  // ACS_ values are looked up at run time, so this can't be a table.
  switch (links)
  {
    case LINK_UP:
    case LINK_DOWN:
    case LINK_UP | LINK_DOWN:                           return ACS_VLINE;
    case LINK_LEFT:
    case LINK_RIGHT:
    case LINK_LEFT | LINK_RIGHT:                        return ACS_HLINE;
    case LINK_DOWN | LINK_RIGHT:                        return ACS_ULCORNER;
    case LINK_DOWN | LINK_LEFT:                         return ACS_URCORNER;
    case LINK_UP | LINK_RIGHT:                          return ACS_LLCORNER;
    case LINK_UP | LINK_LEFT:                           return ACS_LRCORNER;
    case LINK_UP | LINK_DOWN | LINK_RIGHT:              return ACS_LTEE;
    case LINK_UP | LINK_DOWN | LINK_LEFT:               return ACS_RTEE;
    case LINK_LEFT | LINK_RIGHT | LINK_DOWN:            return ACS_TTEE;
    case LINK_LEFT | LINK_RIGHT | LINK_UP:              return ACS_BTEE;
    case LINK_UP | LINK_DOWN | LINK_LEFT | LINK_RIGHT:  return ACS_PLUS;
    default:                                            return ACS_HLINE;  // lone wall, e.g. between two doors
  }
}

void view_origin(int x, int y, int *left, int *top)
{
  *left = x / VIEW_W * VIEW_W;
  *top = y / VIEW_H * VIEW_H;
}

// Terrain or the top item of a pile first, then monsters. Tiles in view
// are drawn pale yellow, tiles seen before are drawn dim from memory
// (items included), and tiles never seen are blank. Walls are drawn as
// connected lines only around rooms; walls that only border corridors or
// rock are left blank. Monsters show only in view.
void draw_level(const Level *lv, int left, int top)
{
  for (int y = top; y < top + VIEW_H; y++)
  {
    for (int x = left; x < left + VIEW_W; x++)
    {
      const Tile *t = &lv->tiles[y][x];
      chtype glyph;

      if (!t->explored)
        glyph = ' ';
      else if (t->first_item != NONE)
        glyph = item_types[lv->items[t->first_item].type].glyph;
      else if (t->terrain != T_WALL)
        glyph = terrain_glyph(t->terrain);
      else if (shown_wall(lv, x, y))
        glyph = wall_glyph(lv, x, y);
      else
        glyph = ' ';

      mvaddch(y - top, x - left, t->visible ? glyph | lit_attr : glyph | A_DIM);
    }
  }

  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &lv->monsters[i];

    bool on_screen = m->x >= left && m->x < left + VIEW_W &&
                     m->y >= top && m->y < top + VIEW_H;

    if (m->alive && on_screen && lv->tiles[m->y][m->x].visible)
      mvaddch(m->y - top, m->x - left, monster_types[m->type].glyph);
  }
}

void draw_message(void)
{
  mvaddstr(MESSAGE_ROW, 0, message_text);
}

// True if the player has seen any tile of the quarter whose top left
// tile is (left, top).
static bool quarter_explored(const Level *lv, int left, int top)
{
  for (int y = top; y < top + VIEW_H; y++)
    for (int x = left; x < left + VIEW_W; x++)
      if (lv->tiles[y][x].explored)
        return true;

  return false;
}

// A small picture of the level's quarters at the right end of the status
// and message lines: @ the player's quarter, + one explored before, and a
// dim . one not seen yet.
static void draw_quarters(void)
{
  int player_left, player_top;

  view_origin(game.player.x, game.player.y, &player_left, &player_top);

  for (int qy = 0; qy < MAP_H / VIEW_H; qy++)
  {
    for (int qx = 0; qx < MAP_W / VIEW_W; qx++)
    {
      int left = qx * VIEW_W;
      int top = qy * VIEW_H;
      chtype c;

      if (left == player_left && top == player_top)
        c = '@' | A_BOLD;
      else if (quarter_explored(game.level, left, top))
        c = '+';
      else
        c = '.' | A_DIM;

      mvaddch(VIEW_H + qy, QUARTERS_COL + qx, c);
    }
  }

  // The frame around it.
  int right = FRAME_LEFT + QUARTERS_W + 1;
  int bottom = FRAME_TOP + QUARTERS_H + 1;

  attron(COLOR_PAIR(PAIR_FRAME));
  mvaddch(FRAME_TOP, FRAME_LEFT, ACS_ULCORNER);
  mvhline(FRAME_TOP, FRAME_LEFT + 1, ACS_HLINE, QUARTERS_W);
  mvaddch(FRAME_TOP, right, ACS_URCORNER);
  mvvline(FRAME_TOP + 1, FRAME_LEFT, ACS_VLINE, QUARTERS_H);
  mvvline(FRAME_TOP + 1, right, ACS_VLINE, QUARTERS_H);
  mvaddch(bottom, FRAME_LEFT, ACS_LLCORNER);
  mvhline(bottom, FRAME_LEFT + 1, ACS_HLINE, QUARTERS_W);
  mvaddch(bottom, right, ACS_LRCORNER);
  attroff(COLOR_PAIR(PAIR_FRAME));
}

// The status line just below the map.
static void draw_status(void)
{
  const Player *p = &game.player;
  int next = xp_for_next_level();

  // "Depth" for the dungeon level, so it isn't confused with XL, the
  // experience level.
  mvprintw(VIEW_H, 0, "Depth: %d  XL: %d  XP: %d", game.depth, p->level, p->xp);

  if (next > 0)
    printw("/%d", next);

  // AC is the worn armor's alone; a weapon's defense isn't counted in it.
  float ac = p->armor == NONE ? 0.0f
                              : item_types[p->pack[p->armor].type].defense;

  printw("  HP: %d/%d  AC: %g  Crowns: %d", p->hp, p->max_hp, ac, p->crowns);

  if (game.player.poison > 0)
  {
    attron(COLOR_PAIR(PAIR_POISON) | A_BOLD);
    addstr("  Poisoned");
    attroff(COLOR_PAIR(PAIR_POISON) | A_BOLD);
  }
}

// The player's quarter of the map with the player on top, then the status
// and message lines. The view flips to another quarter as soon as the
// player steps into it.
static void draw(void)
{
  int left, top;

  view_origin(game.player.x, game.player.y, &left, &top);
  draw_level(game.level, left, top);
  draw_status();
  draw_quarters();
  // After the indicator's frame, which covers a corner of the map's last
  // row, so the player is never hidden under it.
  mvaddch(game.player.y - top, game.player.x - left, '@');
  draw_message();
}

void redraw(void)
{
  erase();
  draw();
  refresh();
}

// Quadrant block characters for a 2x2 group of tiles, indexed by which
// of them are open: bit 0 top left, 1 top right, 2 bottom left, 3 bottom
// right. In order: space ▘ ▝ ▀ ▖ ▌ ▞ ▛ ▗ ▚ ▐ ▜ ▄ ▙ ▟ █
static const wchar_t quadrants[16] = {
  L' ',      L'\u2598', L'\u259D', L'\u2580',
  L'\u2596', L'\u258C', L'\u259E', L'\u259B',
  L'\u2597', L'\u259A', L'\u2590', L'\u259C',
  L'\u2584', L'\u2599', L'\u259F', L'\u2588'
};

// The level map pairs tiles so the two tiles on each side of a boundary
// between quarters share a screen cell, and those cells become the lines
// between the quarters. Rooms keep their walls inside their quarter, so
// boundary tiles only ever hold walls, doors and corridors.
//
// Columns pair tiles 2c-1 and 2c: column 0 is tile 0 alone, and column
// VIEW_W / 2 holds tiles VIEW_W - 1 and VIEW_W. The map's last column,
// always wall, is left off. Rows pair tiles 2r and 2r + 1, so row
// VIEW_H / 2 holds tiles VIEW_H - 1 and VIEW_H.
_Static_assert(VIEW_W % 2 == 0 && VIEW_H % 2 == 1,
               "the level map's lines need an even VIEW_W and an odd VIEW_H");

#define MAP_LINE_COL (VIEW_W / 2)
#define MAP_LINE_ROW (VIEW_H / 2)

static int map_col(int x) { return (x + 1) / 2; }
static int map_row(int y) { return y / 2; }

// A stairs glyph at half size, if the player has seen it.
static void draw_map_stairs(const Level *lv, int x, int y, char glyph)
{
  if (x == NONE || !lv->tiles[y][x].explored)
    return;

  mvaddch(map_row(y), map_col(x),
          lv->tiles[y][x].visible ? glyph | lit_attr : glyph);
}

// The whole level at half size, filling the view: each screen cell is a
// 2x2 group of tiles, drawn as a block showing which of them are explored
// floor, corridor, door or stairs. Groups with a tile in view are pale
// yellow, the rest dim. Dim lines divide the quarters, broken where an
// explored passage crosses. Seen stairs and the player are drawn on top.
static void draw_level_map(const Level *lv)
{
  for (int row = 0; row < VIEW_H; row++)
  {
    for (int col = 0; col < VIEW_W; col++)
    {
      int open = 0;
      bool lit = false;

      for (int i = 0; i < 4; i++)
      {
        int x = col * 2 - 1 + i % 2;
        int y = row * 2 + i / 2;

        if (x < 0)
          continue;

        const Tile *t = &lv->tiles[y][x];

        if (t->explored && t->terrain != T_WALL)
          open |= 1 << i;

        if (t->visible)
          lit = true;
      }

      wchar_t glyph = quadrants[open];
      bool on_line = col == MAP_LINE_COL || row == MAP_LINE_ROW;

      // Lines show where nothing explored is open; a passage crossing
      // between quarters shows as itself, a gap in the line.
      if (on_line && open == 0)
      {
        lit = false;

        if (col == MAP_LINE_COL && row == MAP_LINE_ROW)
          glyph = L'\u253C';   // ┼
        else if (col == MAP_LINE_COL)
          glyph = L'\u2502';   // │
        else
          glyph = L'\u2500';   // ─
      }

      wchar_t text[2] = { glyph, L'\0' };
      cchar_t cell;

      setcchar(&cell, text, lit ? A_NORMAL : A_DIM, lit ? lit_pair : 0, NULL);
      mvadd_wch(row, col, &cell);
    }
  }

  draw_map_stairs(lv, lv->up_x, lv->up_y, '<');
  draw_map_stairs(lv, lv->down_x, lv->down_y, '>');
  mvaddch(map_row(game.player.y), map_col(game.player.x), '@' | A_BOLD);
}

void show_level_map(void)
{
  erase();
  draw_level_map(game.level);
  draw_status();
  mvprintw(MESSAGE_ROW, 0, "Map of level %d. Press any key to return.",
           game.depth);
  refresh();
  getch();
}

void end_turn(void)
{
  game.turn++;
  // Monsters gain their speed in energy, then act in rounds while any
  // has 1 energy left: next to the player they attack, otherwise they
  // move. Fast ones take part in more rounds.
  monsters_gain_energy(game.level);

  while (monsters_ready(game.level))
  {
    monsters_attack();
    monsters_wander(game.level, game.player.x, game.player.y);
    monsters_spend_energy(game.level);
  }

  player_tick();
  level_update_fov(game.level, game.player.x, game.player.y, FOV_RADIUS);
  // After the view update, so only monsters the player can see remark.
  monsters_remark();
}

void go_to_level(int depth)
{
  bool going_down = depth > game.depth;
  Level *lv = &game.levels[depth - 1];

  if (!game.built[depth - 1])
  {
    level_init(lv, depth);
    level_populate(lv);
    game.built[depth - 1] = true;
  }

  game.depth = depth;
  game.level = lv;

  // Arrive on the staircase that leads back the way the player came.
  if (going_down)
  {
    game.player.x = lv->up_x;
    game.player.y = lv->up_y;
  }
  else
  {
    game.player.x = lv->down_x;
    game.player.y = lv->down_y;
  }

  level_update_fov(lv, game.player.x, game.player.y, FOV_RADIUS);
}

void game_loop(void)
{
  int ch;

  draw();

  while((ch = getch()))
  {
    if (ch == 'q')
      break;

    clear_message();

    if (ch == 'S')
    {
      // Save and quit, or say why it didn't work and carry on.
      char err[VIEW_W + 1];

      if (game_save(SAVE_PATH, err, sizeof err))
        break;

      message("%s", err);
    }
    else
      handle_input(ch);

    if (game.player.hp <= 0)
    {
      // Show how it happened, then end the game. There's no save to
      // remove: loading one deletes it.
      message("Press any key.");
      redraw();
      getch();
      break;
    }

    redraw();
  }
}

void close_game(void)
{
  endwin();
}
