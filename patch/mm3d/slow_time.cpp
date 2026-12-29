// The Inverted Song of Time slows the clock to a third, as in the N64 game; this game's halves it.
// The clock advances by the speed register plus SaveData.timeSpeedOffset each tick, whole units of
// which a third is none, so the offset is worked out for each tick and is the game's again after.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

inline constexpr uintptr_t kOffset = kCommonData + kCommonSave + kSaveTimeSpeedOffset;
inline constexpr int32_t kSlowness = 3;

constinit int32_t owed = 0; // thirds of a unit

} // namespace

bool slowClock() {
  if (guest::read<int32_t>(kOffset) >= 0) {
    return false;
  }
  const auto speed = guest::read<int16_t>(guest::read<const void *>(kRegs), kRegTimeSpeed);
  owed += speed;
  const int32_t step = owed / kSlowness;
  owed -= step * kSlowness;
  guest::write<int32_t>(kOffset, step - speed);
  return true;
}

void restoreClock() {
  // The song may have been played again in the tick, back to the usual speed.
  if (guest::read<int32_t>(kOffset) < 0) {
    guest::write<int32_t>(kOffset, kTimeSpeedInverted);
  }
}

} // namespace z3dmods::mm3d
