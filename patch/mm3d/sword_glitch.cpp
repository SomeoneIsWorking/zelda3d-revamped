// The N64 game's Infinite Sword Glitch: a stab from behind the shield that another action cuts off
// leaves the sword's state on, so it goes on hitting. This game takes the state off as it changes
// the action; it is put back.
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_SetAction, from hooks.s.
int32_t setPlayerActionGame(void *play, void *player, uint32_t action, uint32_t flags);

// Player_SetAction, overridden (hooks.s).
int32_t setPlayerAction(void *play, void *player, uint32_t action, uint32_t flags) {
  const auto sword = guest::read<uint8_t>(player, kPlayerSwordState);
  const bool stabbing =
      sword != 0 && guest::read<uint32_t>(player, kPlayerAction) == kPlayerActionShield;
  const auto out = guest::read<uint32_t>(player, kPlayerStateFlags2) & kPlayerState2SwordOut;
  const int32_t set = setPlayerActionGame(play, player, action, flags);
  if (stabbing && set != 0) {
    guest::write<uint8_t>(player, kPlayerSwordState, sword);
    guest::write<uint32_t>(player, kPlayerStateFlags2,
                           guest::read<uint32_t>(player, kPlayerStateFlags2) | out);
  }
  return set;
}

} // namespace z3dmods::mm3d
