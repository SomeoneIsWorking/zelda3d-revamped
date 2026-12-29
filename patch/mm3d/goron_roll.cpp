// Goron Link's roll, also as in the N64 game: held from its start, A keeps him rolling and let go
// stops him. Tapped, he rolls until the next press, as this game has it.
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_ActionGoronRoll, from hooks.s.
void rollGoronGame(void *link, void *play);

namespace {

inline constexpr uint32_t kHoldTicks = 10; // a third of a second

class Roll {
public:
  // Whether A held since the roll began has been let go.
  bool letGo(uint32_t now, bool held) {
    if (now < last_ || now - last_ > 1) {
      ticks_ = 0;
      fromStart_ = true;
    }
    last_ = now;
    if (held) {
      ticks_ += fromStart_ ? 1 : 0;
      return false;
    }
    fromStart_ = false;
    return ticks_ >= kHoldTicks;
  }

private:
  uint32_t last_ = 0;
  uint32_t ticks_ = 0;
  bool fromStart_ = false;
};

constinit Roll roll;

} // namespace

// Player_ActionGoronRoll, overridden (hooks.s): the game ends the roll at a press of A.
void rollGoron(void *link, void *play) {
  auto *input = guest::read<void *>(link, kPlayerPad);
  const bool held = (guest::read<uint32_t>(input, kPadHeld) & kButtonA) != 0;
  if (!roll.letGo(guest::read<uint32_t>(play, kPlayFrames), held)) {
    rollGoronGame(link, play);
    return;
  }
  const auto pressed = guest::read<uint32_t>(input, kPadPressed);
  guest::write<uint32_t>(input, kPadPressed, pressed | kButtonA);
  rollGoronGame(link, play);
  guest::write<uint32_t>(input, kPadPressed, pressed);
}

} // namespace z3dmods::mm3d
