#include <a.h>

#include <stdarg.h>

// Row of the message line, under the status line.
#define MESSAGE_ROW (MAP_H + 1)

// The current message, shown until the next key.
static char message_text[MAP_W + 1];

void message(const char *fmt, ...)
{
  va_list args;

  va_start(args, fmt);
  vsnprintf(message_text, sizeof message_text, fmt, args);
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

// Attributes for tiles in view; set up in curses_setup.
static chtype lit_attr = A_NORMAL;

void curses_setup(void)
{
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
    init_pair(PAIR_FRAME, COLOR_GREEN, -1);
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

// Draw lv's map: terrain or the top item of a pile first, then monsters.
// Tiles in view are drawn pale yellow, tiles seen before are drawn dim
// from memory (items included), and tiles never seen are blank. Walls are
// drawn as connected lines only around rooms; walls that only border
// corridors or rock are left blank. Monsters show only in view.
void draw_level(const Level *lv)
{
  for (int y = 0; y < MAP_H; y++)
  {
    for (int x = 0; x < MAP_W; x++)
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

      mvaddch(y, x, t->visible ? glyph | lit_attr : glyph | A_DIM);
    }
  }

  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &lv->monsters[i];

    if (m->alive && lv->tiles[m->y][m->x].visible)
      mvaddch(m->y, m->x, monster_types[m->type].glyph);
  }
}

void draw_message(void)
{
  mvaddstr(MESSAGE_ROW, 0, message_text);
}

// The map, the player on top, then the status and message lines.
static void draw(void)
{
  draw_level(game.level);
  mvaddch(game.player.y, game.player.x, '@');

  // Status line just below the map.
  mvprintw(MAP_H, 0, "Level: %d  HP: %d/%d  Crowns: %d",
           game.depth, game.player.hp, game.player.max_hp, game.player.crowns);
  draw_message();
}

void end_turn(void)
{
  game.turn++;
  monsters_wander(game.level, game.player.x, game.player.y);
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
      char err[MAP_W + 1];

      if (game_save(SAVE_PATH, err, sizeof err))
        break;

      message("%s", err);
    }
    else
      handle_input(ch);

    erase();
    draw();
  }
}

void close_game(void)
{
  endwin();
}
