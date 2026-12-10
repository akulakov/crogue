// Everything about talking: the c (chat) and t (talk) commands, remarks
// NPCs make on their own, and the dialogue box. What NPCs actually say is
// in npc_text.c.

#include <a.h>

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// ---- Names and lines ----

const char *monster_the(const MonsterType *type)
{
  return isupper((unsigned char)type->name[0]) ? "" : "The ";
}

const char *monster_random_line(const MonsterType *type)
{
  if (type->lines == NULL)
    return NULL;

  int count = 0;

  while (type->lines[count] != NULL)
    count++;

  return type->lines[rand() % count];
}

// ---- Commands ----

// The first monster in the 8 tiles around the player, looking clockwise
// from the one above, that has a conversation tree (want_dialogue) or
// random lines (!want_dialogue). Returns its index, or NONE.
static int16_t find_talker(bool want_dialogue)
{
  static const int dx[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
  static const int dy[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

  for (int d = 0; d < 8; d++)
  {
    int x = game.player.x + dx[d];
    int y = game.player.y + dy[d];

    if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
      continue;

    int16_t id = game.level->tiles[y][x].monster;

    if (id == NONE)
      continue;

    const MonsterType *type = &monster_types[game.level->monsters[id].type];

    if (want_dialogue ? type->dialogue != NULL : type->lines != NULL)
      return id;
  }

  return NONE;
}

static const MonsterType *type_of(int16_t id)
{
  return &monster_types[game.level->monsters[id].type];
}

// 'c': the first neighbour with something to say makes a random remark.
// Takes no turn, so the NPC stays put and the player can chat again.
void chat(void)
{
  int16_t id = find_talker(false);

  if (id == NONE)
  {
    message("There is nobody here to talk to.");
    return;
  }

  const MonsterType *type = type_of(id);

  message("%s%s says: \"%s\"", monster_the(type), type->name,
          monster_random_line(type));
}

// 't': hold a conversation with the first neighbour that has one. Takes
// no turn, like c.
void talk(void)
{
  int16_t id = find_talker(true);

  if (id != NONE)
  {
    const MonsterType *type = type_of(id);

    run_dialogue(type->name, type->dialogue);
    return;
  }

  // Someone who can chat but has no conversation: say so, so the player
  // knows to try c instead.
  id = find_talker(false);

  if (id != NONE)
    message("%s%s just shrugs.", monster_the(type_of(id)), type_of(id)->name);
  else
    message("There is nobody here to talk to.");
}

// ---- Remarks ----

// Each turn, a monster in view with something to say has a 1 in this
// many chance of saying it unprompted.
#define REMARK_CHANCE 30

// Let at most one monster in view make a remark of its own. Skipped if
// something else has already been said this turn, so it never hides the
// result of the player's own action.
void monsters_remark(void)
{
  if (message_shown())
    return;

  for (int i = 0; i < MAX_MONSTERS; i++)
  {
    const Monster *m = &game.level->monsters[i];

    if (!m->alive || !game.level->tiles[m->y][m->x].visible)
      continue;

    const MonsterType *type = &monster_types[m->type];

    if (type->lines == NULL || rand() % REMARK_CHANCE != 0)
      continue;

    message("%s%s mutters: \"%s\"", monster_the(type), type->name,
            monster_random_line(type));
    return;
  }
}

// ---- Dialogue box ----

// Most rows the NPC's line may take in the box.
#define REPLY_ROWS 3

// Box size, borders included: the NPC's line, a blank row, then a row
// for each choice. It sits over the bottom of the map on screen.
#define BOX_H (2 + REPLY_ROWS + 1 + MAX_CHOICES)
#define BOX_W VIEW_W

// Where text starts inside the box, and how wide it may be.
#define TEXT_COL 2
#define TEXT_W   (BOX_W - 2 * TEXT_COL)

#define KEY_ESCAPE 27

// Write `text` into win from (row, col), breaking lines between words so
// none is wider than `width`. A single word longer than that is cut off.
// Returns how many rows it used.
static int wrap_text(WINDOW *win, int row, int col, int width, const char *text)
{
  int first_row = row;
  int used = 0;   // columns used on the current row

  while (*text != '\0')
  {
    while (*text == ' ')
      text++;

    if (*text == '\0')
      break;

    int len = strcspn(text, " ");

    if (used > 0 && used + 1 + len > width)
    {
      row++;
      used = 0;
    }

    if (used > 0)
      used++;   // the space between words

    mvwaddnstr(win, row, col + used, text, len < width ? len : width);
    used += len;
    text += len;
  }

  return row - first_row + 1;
}

void run_dialogue(const char *name, const DialogueNode *tree)
{
  static const char hint[] = " press a letter, or Esc to leave ";
  WINDOW *win = newwin(BOX_H, BOX_W, VIEW_H - BOX_H, 0);
  int node = 0;

  while (node != DIALOGUE_END)
  {
    const DialogueNode *n = &tree[node];

    werase(win);
    box(win, 0, 0);
    mvwprintw(win, 0, TEXT_COL, " %s ", name);
    mvwaddstr(win, BOX_H - 1, BOX_W - (int)strlen(hint) - TEXT_COL, hint);

    int row = 1 + wrap_text(win, 1, TEXT_COL, TEXT_W, n->npc) + 1;
    int count = 0;

    while (count < MAX_CHOICES && n->choices[count].text != NULL)
    {
      mvwprintw(win, row + count, TEXT_COL, "%c) %s",
                'a' + count, n->choices[count].text);
      count++;
    }

    wrefresh(win);

    int key = wgetch(win);

    if (key == KEY_ESCAPE)
      break;

    int pick = key - 'a';

    // Any other key leaves the box as it is.
    if (pick >= 0 && pick < count)
      node = n->choices[pick].next;
  }

  delwin(win);
}
