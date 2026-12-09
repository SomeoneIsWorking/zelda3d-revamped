// Quick Text: every text box prints in full on its first frame.
#include "../common/guest.hpp"
#include "options.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Message_LayoutText, Text_ParseNextCharacter_maybe and MessageText_InstantOff, from
// hooks.s.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): Message_LayoutText's own arguments.
int32_t layoutTextGame(void *layout, void *parser, const char *start, uint32_t count, void *text);
const char *parseNextGame(void *parser, const char *next);
void instantOffGame(void *text);

namespace {

using TextMethodFn = void (*)(void *text);

// The message Message_LayoutText is laying out: its text object and its first character.
struct Laying {
  void *text;
  const char *start;
};

constinit Laying laying{};

bool quickTextOn() {
  return options().quickText != 0;
}

bool startsBox(const char *next, const char *start) {
  if (next == start) {
    return true;
  }
  return static_cast<uint8_t>(next[-2]) == kTextCtrlPrefix &&
         static_cast<uint8_t>(next[-1]) == kTextCtrlWaitForInput;
}

} // namespace

// Message_LayoutText, overridden: the game's, with the message it lays out known to its parses.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): Message_LayoutText's own arguments.
int32_t layoutText(void *layout, void *parser, const char *start, uint32_t count, void *text) {
  const Laying outer = laying;
  laying = {text, start};
  const int32_t length = layoutTextGame(layout, parser, start, count, text);
  laying = outer;
  return length;
}

// Text_ParseNextCharacter_maybe, overridden: Message_LayoutText (its one caller) parses each
// element with it; with Quick Text on, a box's first element turns instant text on first.
const char *parseNext(void *parser, const char *next) {
  if (laying.text != nullptr && quickTextOn() && startsBox(next, laying.start)) {
    const auto vtable = guest::read<uintptr_t>(laying.text, 0);
    guest::function<TextMethodFn>(guest::read<uintptr_t>(vtable + kTextInstantOnSlot))(laying.text);
  }
  return parseNextGame(parser, next);
}

// MessageText_InstantOff, overridden: control code 0x05 does nothing with Quick Text on.
void instantOff(void *text) {
  if (!quickTextOn()) {
    instantOffGame(text);
  }
}

} // namespace z3dmods::oot3d
