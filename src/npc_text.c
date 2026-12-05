// What NPCs say: the random lines for c (chat) and remarks, and the
// conversation trees for t (talk). Only text lives here; talk.c has the
// code that uses it, and monster_types[] in game.c links each NPC to its
// lines and tree.

#include <game.h>

#include <stddef.h>

// ---- Helios ----

const char *const helios_lines[] = {
  "We only have the pale flowers, that's all we ever get.",
  "Coveting my fan and my emeralds, are they?",
  "Orcs spit on the floor, trolls spit on the floor... if this is the Under-earth, does the floor need be covered with spittle?",
  "I could bet anything this cave is under a swamp... my rheumes swear to it.",
  "There is no way up, only down, down, ...down.",
  NULL
};

// Nodes of Helios's conversation, by name.
enum { H_START, H_WHO, H_SUN, H_REAL, H_DEPTHS, H_ADVICE, H_OTHERS };

const DialogueNode helios_talk[] = {
  [H_START] = {
    "We live under a swamp, I tell you. But we can't be truly certain -- why can look up through hundreds of fathoms of heavy rock. "
    "What do you want?", {
      { "Who are you?",                       H_WHO },
      { "What's further down?",               H_DEPTHS },
      { "Why don't the other goblins talk?",  H_OTHERS },
      { "Nothing. Goodbye.",                  DIALOGUE_END } } },
  [H_WHO] = {
    "Helios. Or perhaps just a small candle, like the ones we use here in the Under-earth to scuttle around and not to break our skulls open on the nearest rock outcrop."
    , {
      { "Have you ever seen it?",             H_SUN },
      { "Let me ask something else.",         H_START } } },
  [H_SUN] = {
    "Never. I've climbed every stair I could find, and there's always "
    "another ceiling. Maybe the sun is a story they tell hatchlings.", {
      { "It's real. I've seen it.",           H_REAL },
      { "Maybe it is.",                       H_START } } },
  [H_REAL] = {
    "You... truly? Then the stairs must end somewhere. If you find the "
    "way, come back and tell me. I'll be here. Where else would I be?", {
      { "Let me ask something else.",         H_START },
      { "I will. Goodbye, Helios.",           DIALOGUE_END } } },
  [H_DEPTHS] = {
    "Deeper is meaner. Orcs first, then trolls, big as doors. Trolls are "
    "slow to anger, and slower to forget.", {
      { "Any advice?",                        H_ADVICE },
      { "Let me ask something else.",         H_START } } },
  [H_ADVICE] = {
    "Pick up what glitters, but don't trust everything that shines. And "
    "if a corridor goes on too long, turn back.", {
      { "Thanks. Something else...",          H_START },
      { "Thanks. Goodbye.",                   DIALOGUE_END } } },
  [H_OTHERS] = {
    "They forgot how. Talking is like a tunnel: stop digging and it fills "
    "in. I talk to the walls so mine stays open.", {
      { "Let me ask something else.",         H_START },
      { "Goodbye, Helios.",                   DIALOGUE_END } } },
};
