// Deku Link's hops over water keep their speed as in the N64 game. In the air the game takes the
// same share of his speed every tick as there, at 30 ticks a second against 20, so each hop is
// slower and shorter than the one before: a third of what the air took goes back as the next hop
// starts.
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_AutoJump, from hooks.s.
void autoJumpGame(void *play, void *player, uint32_t sfx);

namespace {

inline constexpr float kReturned = 1.0F / 3.0F;

constinit float hopSpeed = 0.0F; // as the last hop started

} // namespace

// Player_AutoJump, overridden (hooks.s).
void autoJump(void *play, void *player, uint32_t sfx) {
  const bool hop = guest::read<uint8_t>(player, kPlayerForm) == kPlayerFormDeku &&
                   guest::read<float>(player, kPlayerWaterDepth) > 0.0F;
  if (hop && guest::read<uint8_t>(player, kPlayerDekuHops) < kDekuHops) {
    const float speed = guest::read<float>(player, kPlayerSpeed);
    if (speed > 0.0F && speed < hopSpeed) {
      guest::write<float>(player, kPlayerSpeed, speed + (hopSpeed - speed) * kReturned);
    }
  }
  autoJumpGame(play, player, sfx);
  hopSpeed = hop ? guest::read<float>(player, kPlayerSpeed) : 0.0F;
}

} // namespace z3dmods::mm3d
