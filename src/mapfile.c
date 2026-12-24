// Maps as text files: one line per map row, one character per tile, so a
// file looks much like the map on screen.
//
//   #   wall that borders a room       .   room floor
//   ' ' rock (any other wall)          ,   corridor
//   +   door                           < > up and down stairs
//   ~   shallow water                  =   deep water
//
// '#' and ' ' load the same way; saving picks one by what's next to it.
// Short lines and missing rows are filled with rock, and trailing spaces
// are left off when saving. The outer edge of the map must be wall.

#include <game.h>

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Write a printf-style error into err and return false, so callers can
// `return fail(...)`.
static bool fail(char *err, size_t err_size, const char *fmt, ...)
  __attribute__((format(printf, 3, 4)));

static bool fail(char *err, size_t err_size, const char *fmt, ...)
{
  va_list args;

  va_start(args, fmt);
  vsnprintf(err, err_size, fmt, args);
  va_end(args);
  return false;
}

// True if any of the 8 tiles around (x, y) is inside a room, which makes
// a wall there one that's drawn.
static bool next_to_room(const Level *lv, int x, int y)
{
  for (int ny = y - 1; ny <= y + 1; ny++)
  {
    for (int nx = x - 1; nx <= x + 1; nx++)
    {
      if (nx < 0 || nx >= MAP_W || ny < 0 || ny >= MAP_H)
        continue;

      uint8_t t = lv->tiles[ny][nx].terrain;

      if (t != T_WALL && t != T_CORRIDOR && t != T_DOOR)
        return true;
    }
  }

  return false;
}


static char tile_char(const Level *lv, int x, int y)
{
  switch (lv->tiles[y][x].terrain)
  {
    case T_FLOOR:       return '.';
    case T_CORRIDOR:    return ',';
    case T_DOOR:        return '+';
    case T_STAIRS_UP:   return '<';
    case T_STAIRS_DOWN: return '>';
    case T_SHALLOW:     return '~';
    case T_DEEP:        return '=';
    default:            return next_to_room(lv, x, y) ? '#' : ' ';
  }
}

// The terrain a file character stands for, or -1 if it isn't one.
static int char_terrain(char c)
{
  switch (c)
  {
    case '#':
    case ' ': return T_WALL;
    case '.': return T_FLOOR;
    case ',': return T_CORRIDOR;
    case '+': return T_DOOR;
    case '<': return T_STAIRS_UP;
    case '>': return T_STAIRS_DOWN;
    case '~': return T_SHALLOW;
    case '=': return T_DEEP;
    default:  return -1;
  }
}

bool map_save(const Level *lv, const char *path, char *err, size_t err_size)
{
  FILE *f = fopen(path, "w");

  if (f == NULL)
    return fail(err, err_size, "Can't write %s: %s", path, strerror(errno));

  for (int y = 0; y < MAP_H; y++)
  {
    char line[MAP_W];
    int len = MAP_W;

    for (int x = 0; x < MAP_W; x++)
      line[x] = tile_char(lv, x, y);

    while (len > 0 && line[len - 1] == ' ')
      len--;

    fprintf(f, "%.*s\n", len, line);
  }

  bool write_error = ferror(f);

  // fclose can fail too, e.g. on a full disk, when the last of the file
  // is written out.
  if (fclose(f) != 0 || write_error)
    return fail(err, err_size, "Can't write %s: %s", path, strerror(errno));

  return true;
}

bool map_load(Level *lv, const char *path, char *err, size_t err_size)
{
  FILE *f = fopen(path, "r");

  if (f == NULL)
    return fail(err, err_size, "Can't open %s: %s", path, strerror(errno));

  // Read into a copy, so a bad file leaves *lv as it was.
  static Level new_lv;

  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++)
      new_lv.tiles[y][x] = (Tile){
        .terrain = T_WALL, .monster = NONE, .first_item = NONE
      };

  for (int i = 0; i < MAX_MONSTERS; i++)
    new_lv.monsters[i] = (Monster){ .alive = false };

  for (int i = 0; i < MAX_ITEMS; i++)
    new_lv.items[i] = (Item){ .used = false, .next = NONE };

  new_lv.room_count = 0;
  new_lv.up_x = new_lv.up_y = NONE;
  new_lv.down_x = new_lv.down_y = NONE;

  // Room for a full row, "\r\n" and the '\0', plus one more so a row
  // that's too long shows up as one.
  char buf[MAP_W + 4];
  int y = 0;

  while (fgets(buf, sizeof buf, f) != NULL)
  {
    int len = (int)strcspn(buf, "\r\n");
    int line = y + 1;

    if (len > MAP_W)
    {
      fclose(f);
      return fail(err, err_size, "%s line %d: longer than %d tiles",
                  path, line, MAP_W);
    }

    if (y >= MAP_H)
    {
      if (len == 0)
        continue;   // blank lines at the end are fine

      fclose(f);
      return fail(err, err_size, "%s: more than %d rows", path, MAP_H);
    }

    for (int x = 0; x < len; x++)
    {
      int t = char_terrain(buf[x]);

      if (t < 0)
      {
        fclose(f);
        return fail(err, err_size, "%s line %d, column %d: unknown tile '%c'",
                    path, line, x + 1, buf[x]);
      }

      if (t == T_STAIRS_UP || t == T_STAIRS_DOWN)
      {
        int *sx = t == T_STAIRS_UP ? &new_lv.up_x : &new_lv.down_x;
        int *sy = t == T_STAIRS_UP ? &new_lv.up_y : &new_lv.down_y;

        if (*sx != NONE)
        {
          fclose(f);
          return fail(err, err_size, "%s line %d, column %d: a second '%c'",
                      path, line, x + 1, buf[x]);
        }

        *sx = x;
        *sy = y;
      }

      new_lv.tiles[y][x].terrain = t;
    }

    y++;
  }

  bool read_error = ferror(f);

  fclose(f);

  if (read_error)
    return fail(err, err_size, "Can't read %s", path);

  for (int y = 0; y < MAP_H; y++)
  {
    for (int x = 0; x < MAP_W; x++)
    {
      bool edge = x == 0 || x == MAP_W - 1 || y == 0 || y == MAP_H - 1;

      if (edge && new_lv.tiles[y][x].terrain != T_WALL)
        return fail(err, err_size,
                    "%s line %d, column %d: the map's edge must be wall",
                    path, y + 1, x + 1);
    }
  }

  *lv = new_lv;
  return true;
}
