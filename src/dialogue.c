#include <a.h>

#include <string.h>

// Most rows the NPC's line may take in the box.
#define REPLY_ROWS 3

// Box size, borders included: the NPC's line, a blank row, then a row
// for each choice. It sits over the bottom of the map.
#define BOX_H (2 + REPLY_ROWS + 1 + MAX_CHOICES)
#define BOX_W MAP_W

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
  static const char hint[] = " press a number, or Esc to leave ";
  WINDOW *win = newwin(BOX_H, BOX_W, MAP_H - BOX_H, 0);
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
      mvwprintw(win, row + count, TEXT_COL, "%d) %s",
                count + 1, n->choices[count].text);
      count++;
    }

    wrefresh(win);

    int key = wgetch(win);

    if (key == KEY_ESCAPE)
      break;

    int pick = key - '1';

    // Any other key leaves the box as it is.
    if (pick >= 0 && pick < count)
      node = n->choices[pick].next;
  }

  delwin(win);
}
