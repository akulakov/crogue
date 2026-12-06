// Saving and loading the game: the whole `game` struct is written to one
// binary file as it is in memory, after a short header. This works
// because Game holds only plain values and table indexes; the one
// pointer, game.level, is set again on loading. Keep it that way: store
// indexes in Game, never pointers.
//
// A save only loads into the same build of the game that wrote it. The
// header's size check catches most changes to Game; raise SAVE_VERSION
// for one that keeps the size the same, such as reordering fields or
// changing what a field means.

#include <a.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>

#define SAVE_VERSION 1

// Marks a file as a save of this game.
static const char save_magic[4] = { 'C', 'R', 'G', 'S' };

typedef struct
{
  char     magic[4];
  uint32_t version;
  uint32_t size;       // sizeof(Game) in the build that wrote it
} SaveHeader;

bool game_save(const char *path, char *err, size_t err_size)
{
  // Write a temporary file and rename it over the save only once it's
  // complete, so a crash or full disk can't leave half a save behind.
  char tmp[256];

  snprintf(tmp, sizeof tmp, "%s.tmp", path);

  FILE *f = fopen(tmp, "wb");

  if (f == NULL)
  {
    snprintf(err, err_size, "Can't save to %s: %s", tmp, strerror(errno));
    return false;
  }

  SaveHeader header = { .version = SAVE_VERSION, .size = sizeof game };

  memcpy(header.magic, save_magic, sizeof header.magic);

  bool ok = fwrite(&header, sizeof header, 1, f) == 1 &&
            fwrite(&game, sizeof game, 1, f) == 1;

  // fclose can fail too, when the last of the file is written out.
  if (fclose(f) != 0)
    ok = false;

  if (!ok || rename(tmp, path) != 0)
  {
    snprintf(err, err_size, "Can't save to %s: %s", path, strerror(errno));
    remove(tmp);
    return false;
  }

  return true;
}

LoadResult game_load(const char *path, char *err, size_t err_size)
{
  FILE *f = fopen(path, "rb");

  if (f == NULL)
  {
    if (errno == ENOENT)
      return LOAD_NONE;

    snprintf(err, err_size, "Can't open %s: %s", path, strerror(errno));
    return LOAD_FAILED;
  }

  // Read into a copy, so a bad file leaves `game` as it was.
  static Game loaded;
  SaveHeader header;
  bool whole = fread(&header, sizeof header, 1, f) == 1;

  if (whole && memcmp(header.magic, save_magic, sizeof header.magic) != 0)
  {
    fclose(f);
    snprintf(err, err_size, "%s isn't a saved game.", path);
    return LOAD_FAILED;
  }

  if (whole && (header.version != SAVE_VERSION || header.size != sizeof game))
  {
    fclose(f);
    snprintf(err, err_size,
             "%s was saved by another version of the game, so it can't be "
             "loaded. Delete it to start a new game.", path);
    return LOAD_FAILED;
  }

  whole = whole && fread(&loaded, sizeof loaded, 1, f) == 1;
  fclose(f);

  if (!whole)
  {
    snprintf(err, err_size, "%s is cut short, so it can't be loaded.", path);
    return LOAD_FAILED;
  }

  game = loaded;
  game.level = &game.levels[game.depth - 1];
  return LOAD_OK;
}
