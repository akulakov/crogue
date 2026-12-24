#include <a.h>

#include <locale.h>
#include <stdarg.h>
#include <string.h>

// Row of the message line, under the status line.
#define MESSAGE_ROW (VIEW_H + 1)
#define CONDITION_ROW (VIEW_H + 2)

// A spider's web, drawn over any items under it so the player sees it.
#define WEB_GLYPH '^'


// The 2x2 quarter indicator, as coloured blocks at the right end of the
// message and condition lines, below the status line and clear of the
// map.
#define QUARTERS_W (MAP_W / VIEW_W)
#define QUARTERS_H (MAP_H / VIEW_H)
#define QUARTERS_COL (VIEW_W - QUARTERS_W)
#define QUARTERS_ROW MESSAGE_ROW

// Width of the message lines, leaving a gap before the indicator.
#define MESSAGE_W (QUARTERS_COL - 1)

// A message too long for one line goes on into the conditions line below
// it, covering the conditions until the next key. Anything past this many
// lines is cut off.
#define MESSAGE_LINES 2

// The current message, shown until the next key. Room for more than
// fits on the lines, since it is wrapped at spaces when drawn.
static char message_text[MESSAGE_LINES * MESSAGE_W + 1];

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

    // Always grey on black, whatever the terminal's own colours, so a
    // light theme doesn't put the game on white. In the 256-colour
    // palette, 16 is black and 250 light grey; those are fixed, while
    // the first 16 colours belong to the terminal's theme, which may
    // remap them. With only 8 colours, the basic ones have to do.
    bool many = COLORS >= 256;
    short fg = many ? 250 : COLOR_WHITE;
    short bg = many ? 16 : COLOR_BLACK;

    // Sets pair 0, used by everything drawn without a pair of its own,
    // and so the colour erase() fills the screen with.
    assume_default_colors(fg, bg);

    // 229 is pale yellow (#ffffaf) in the 256-colour palette.
    init_pair(PAIR_LIT, many ? 229 : COLOR_YELLOW, bg);
    lit_attr = COLOR_PAIR(PAIR_LIT);
    lit_pair = PAIR_LIT;
    init_pair(PAIR_PEN, COLOR_BLACK, COLOR_GREEN);
    // Blocks are spaces, so only the background shows. 244 and 237 are
    // mid and dark grey in the 256-colour palette; with only 8 colours,
    // white and blue stand in for them.
    init_pair(PAIR_QUARTER_HERE, fg, COLOR_GREEN);
    init_pair(PAIR_QUARTER_SEEN, fg, many ? 244 : COLOR_WHITE);
    init_pair(PAIR_QUARTER_UNSEEN, fg, many ? 237 : COLOR_BLUE);
    init_pair(PAIR_POISON, COLOR_GREEN, bg);
    // 208 is orange.
    init_pair(PAIR_EXPLOSION, many ? 208 : COLOR_RED, bg);
    // 226 is bright yellow.
    init_pair(PAIR_LIGHT, many ? 226 : COLOR_YELLOW, bg);
    // Fire: 220 gold, 208 orange and 196 red. With only 8 colours there's
    // no orange, so it's yellow or red too.
    init_pair(PAIR_FIRE_YELLOW, many ? 220 : COLOR_YELLOW, bg);
    init_pair(PAIR_FIRE_ORANGE, many ? 208 : COLOR_YELLOW, bg);
    init_pair(PAIR_FIRE_RED, many ? 196 : COLOR_RED, bg);
    // 213 is light magenta.
    init_pair(PAIR_SENSED, many ? 213 : COLOR_MAGENTA, bg);
    // 117 is light blue and 33 a darker one.
    init_pair(PAIR_SHALLOW, many ? 117 : COLOR_CYAN, bg);
    init_pair(PAIR_DEEP, many ? 33 : COLOR_BLUE, bg);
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
    case T_SHALLOW:
    case T_DEEP:        return '~';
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
      chtype lit = lit_attr;
      chtype dim = A_DIM;

      if (!t->explored)
        glyph = ' ';
      else if (t->web)
        glyph = WEB_GLYPH;
      else if (t->first_item != NONE)
        glyph = item_types[lv->items[t->first_item].type].glyph;
      else if (is_water(t->terrain))
      {
        // Water keeps its colour out of view too, since only that tells
        // shallow from deep.
        glyph = terrain_glyph(t->terrain);
        lit = COLOR_PAIR(t->terrain == T_DEEP ? PAIR_DEEP : PAIR_SHALLOW);
        dim |= lit;
      }
      else if (t->terrain != T_WALL)
        glyph = terrain_glyph(t->terrain);
      else if (shown_wall(lv, x, y))
        glyph = wall_glyph(lv, x, y);
      else
        glyph = ' ';

      mvaddch(y - top, x - left, glyph | (t->visible ? lit : dim));
    }
  }

  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &lv->monsters[i];

    bool on_screen = m->x >= left && m->x < left + VIEW_W &&
                     m->y >= top && m->y < top + VIEW_H;

    if (!m->alive || !on_screen)
      continue;

    const Tile *t = &lv->tiles[m->y][m->x];

    // A hidden mimic is drawn like the item it pretends to be: remembered
    // out of view too, so it doesn't vanish when the player looks away.
    if (m->disguise != NONE && t->explored)
    {
      chtype glyph = item_types[m->disguise].glyph;

      mvaddch(m->y - top, m->x - left,
              t->visible ? glyph | lit_attr : glyph | A_DIM);
    }
    else if (m->disguise == NONE && t->visible && !monster_unseen(lv, i))
    {
      const MonsterType *type = &monster_types[m->type];
      // An invisible monster only glimpsed this turn is drawn dim, to show
      // it's a fleeting sight.
      chtype attr = type->light_radius > 0 ? COLOR_PAIR(PAIR_LIGHT) | A_BOLD
                  : type->invisible        ? A_DIM
                  : A_NORMAL;

      mvaddch(m->y - top, m->x - left, type->glyph | attr);
    }
  }
}

void draw_message(void)
{
  const char *rest = message_text;

  for (int line = 0; line < MESSAGE_LINES && *rest != '\0'; line++)
  {
    int len = (int)strlen(rest);

    // Break at the last space that fits, or mid-word if there's none.
    if (len > MESSAGE_W)
    {
      int cut = MESSAGE_W;

      while (cut > 0 && rest[cut] != ' ')
        cut--;

      len = cut > 0 ? cut : MESSAGE_W;
    }

    // Blank the line first, in case it held conditions.
    mvprintw(MESSAGE_ROW + line, 0, "%-*.*s", MESSAGE_W, len, rest);
    rest += len;

    while (*rest == ' ')
      rest++;
  }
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

// A small picture of the level's quarters, one coloured block each:
// green for the player's quarter, mid grey for one explored before, dark
// grey for one not seen yet. Nothing on the map looks like a solid block,
// so it can't be taken for a room. Without colours, reverse video and a
// dim dot stand in.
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
      bool here = left == player_left && top == player_top;
      bool seen = quarter_explored(game.level, left, top);
      chtype c;

      if (has_colors())
        c = ' ' | COLOR_PAIR(here ? PAIR_QUARTER_HERE
                             : seen ? PAIR_QUARTER_SEEN
                             : PAIR_QUARTER_UNSEEN);
      else
        c = here ? ' ' | A_REVERSE | A_BOLD
          : seen ? ' ' | A_REVERSE
          : '.' | A_DIM;

      mvaddch(QUARTERS_ROW + qy, QUARTERS_COL + qx, c);
    }
  }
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
                              : item_defense(&p->pack[p->armor]);

  printw("  HP: %d/%d  AC: %g  Crowns: %d", p->hp, player_max_hp(), ac,
         p->crowns);

  // Conditions go on the line under the message, which the status line
  // has no room left for.
  move(CONDITION_ROW, 0);

  int stage = hunger_stage();

  if (stage > 0)
  {
    attron(A_BOLD);
    printw("%s  ", hunger_name(stage));
    attroff(A_BOLD);
  }

  if (game.player.poison > 0)
  {
    attron(COLOR_PAIR(PAIR_POISON) | A_BOLD);
    addstr("Poisoned  ");
    attroff(COLOR_PAIR(PAIR_POISON) | A_BOLD);
  }

  if (game.player.stun > 0)
  {
    attron(A_BOLD);
    addstr("Stunned  ");
    attroff(A_BOLD);
  }

  if (game.player.stuck > 0)
  {
    attron(A_BOLD);
    addstr("Stuck  ");
    attroff(A_BOLD);
  }

  if (game.player.blind > 0)
  {
    attron(A_BOLD);
    addstr("Blind  ");
    attroff(A_BOLD);
  }

  if (game.player.slow > 0)
  {
    attron(A_BOLD);
    addstr("Slow");
    attroff(A_BOLD);
  }
}

// Monsters the player senses but doesn't see, in their own colour. Only
// the monster shows, not the map around it. Shapeshifters show as what
// they really are.
static void draw_sensed(int left, int top)
{
  for (int16_t i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &game.level->monsters[i];

    if (!player_senses(i) || m->x < left || m->x >= left + VIEW_W ||
        m->y < top || m->y >= top + VIEW_H)
      continue;

    if (game.level->tiles[m->y][m->x].visible &&
        !monster_unseen(game.level, i))
      continue;

    mvaddch(m->y - top, m->x - left,
            monster_types[m->true_type].glyph | COLOR_PAIR(PAIR_SENSED) |
            A_BOLD);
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
  draw_sensed(left, top);
  draw_status();
  mvaddch(game.player.y - top, game.player.x - left, '@');
  draw_message();
  draw_quarters();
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

// True if a living, visible light is on the current level.
static bool level_has_light(void)
{
  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &game.level->monsters[i];

    if (m->alive && m->disguise == NONE &&
        monster_types[m->type].light_radius > 0)
      return true;
  }

  return false;
}

void update_view(void)
{
  Level *lv = game.level;
  int px = game.player.x;
  int py = game.player.y;

  if (game.player.blind > 0)
  {
    level_update_fov(lv, px, py, 0);
    return;
  }

  if (!level_has_light())
  {
    level_update_fov(lv, px, py, FOV_RADIUS);
    return;
  }

  // Lights can be seen from any distance, so first find every tile in
  // line of sight, however far, then the ordinary view on top of it.
  static bool in_sight[MAP_H][MAP_W];

  level_update_fov(lv, px, py, MAP_W);

  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      in_sight[y][x] = lv->tiles[y][x].visible;

  level_update_fov(lv, px, py, FOV_RADIUS);

  // Every light in sight shows the tiles around it that are in sight too.
  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &lv->monsters[i];
    int r = monster_types[m->type].light_radius;

    if (!m->alive || m->disguise != NONE || r == 0 || !in_sight[m->y][m->x])
      continue;

    for (int y = m->y - r; y <= m->y + r; y++)
      for (int x = m->x - r; x <= m->x + r; x++)
        if (x >= 0 && x < MAP_W && y >= 0 && y < MAP_H && in_sight[y][x])
        {
          lv->tiles[y][x].visible = true;
          lv->tiles[y][x].explored = true;
        }
  }
}

// "You glimpse a stalker!" for each invisible monster newly noticed this
// turn and in view, unless it attacked: its attack message names it
// already. One the player senses anyway is no surprise, so it's skipped. Called after the view update.
static void report_glimpses(void)
{
  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &game.level->monsters[i];
    const MonsterType *type = &monster_types[m->type];

    if (m->alive && type->invisible && m->noticed && !m->was_noticed &&
        !m->attacked && !player_senses(i) &&
        game.level->tiles[m->y][m->x].visible)
      message("You glimpse %s %s!",
              strchr("aeiou", type->name[0]) ? "an" : "a", type->name);
  }
}

void end_turn(void)
{
  game.turn++;
  // Before energy is handed out, so a new shape has its own speed at once.
  monsters_shapeshift();

  // Monsters gain their speed in energy, then act in rounds while any
  // has 1 energy left: next to the player they attack, otherwise they
  // move. Fast ones take part in more rounds.
  monsters_gain_energy(game.level);

  // Slowed, the player is half as fast: monsters get a second turn's
  // worth of energy.
  if (game.player.slow > 0)
    monsters_gain_energy(game.level);

  // Attacks may roll again, with a better chance.
  monsters_roll_notice(game.level);

  while (monsters_ready(game.level))
  {
    monsters_attack();
    monsters_breathe();
    monsters_wander(game.level, game.player.x, game.player.y);
    monsters_spend_energy(game.level);
  }

  player_tick();
  update_view();
  // After the view update, so only monsters the player can see are
  // glimpsed or remark.
  report_glimpses();
  monsters_remark();
}

void go_to_level(int depth)
{
  bool going_down = depth > game.depth;
  Level *lv = &game.levels[depth - 1];

  if (!game.built[depth - 1])
  {
    level_init(lv, depth);
    level_populate(lv, depth);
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

  update_view();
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
      // Show how it happened, then end the game once q is pressed, so a
      // key already on its way, such as the next step of an attack,
      // can't close the screen before the player has read it. There's
      // no save to remove: loading one deletes it.
      message("Press q to quit.");
      redraw();

      while (getch() != 'q')
        ;

      break;
    }

    redraw();
  }
}

void close_game(void)
{
  endwin();
}
