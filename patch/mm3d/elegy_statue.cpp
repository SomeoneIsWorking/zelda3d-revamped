// The Elegy of Emptiness's statue stands at once and Link is free as soon as it does: the game
// shows him playing for four seconds, and one made before first fades out where it stood. He is not
// free before it stands, so that no switch comes up under him in between.
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_ActionElegy, from hooks.s.
void playElegyGame(void *link, void *play);

namespace {

inline constexpr int16_t kTicksToStand = 3;

} // namespace

// Player_ActionElegy, overridden (hooks.s).
void playElegy(void *link, void *play) {
  playElegyGame(link, play);
  if (guest::read<int16_t>(link, kPlayerActionCounter) != kElegyStatueTick) {
    return;
  }
  const auto form = guest::read<uint8_t>(link, kPlayerForm);
  if (auto *statue = guest::read<void *>(play, kPlayElegyStatues + form * sizeof(uint32_t));
      statue != nullptr) {
    guest::write<uint8_t>(statue, kEnTorch2Wait, 0);
    guest::write<int16_t>(statue, kEnTorch2Alpha, 0);
  }
  guest::write<int16_t>(link, kPlayerActionCounter, kElegyLastTick - kTicksToStand);
}

} // namespace z3dmods::mm3d
