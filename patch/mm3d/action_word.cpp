// The action button's word where the game has none for unmasked Link: standing with nothing to do,
// the button calls Tatl out, and puts her away again. For the first this is a word of our own,
// which the app's HUD shows as her picture (hud.toml); for the second the game's Put Away, which it
// shows only after a while (decomp docs/hud.md "The A button's word").
#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

// Above every word of the game's, whose own icon shows nothing for it. hud.toml has it too.
constexpr uint16_t kWordCallTatl = 60;
// From this on he holds a weapon, which the button puts away first.
constexpr int8_t kFirstWeapon = 3;

// What stands in the game's field in place of its "none".
uint16_t ours = kDoActionNone;

uint16_t wordFor(void *play) {
  const void *const player = playerOf(play);
  if (player == nullptr || !inPlainPlay(play) ||
      guest::read<uint8_t>(player, kPlayerForm) != kPlayerFormHuman ||
      guest::read<uintptr_t>(player, kPlayerAction) != kPlayerActionIdle ||
      guest::read<int8_t>(player, kPlayerHeldItemAction) >= kFirstWeapon ||
      (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1Swimming) != 0) {
    return kDoActionNone;
  }
  const bool out = (guest::read<uint32_t>(player, kPlayerStateFlags2) & kPlayerState2TatlOut) != 0;
  return out ? kDoActionPutAway : kWordCallTatl;
}

} // namespace

// The game writes its word only as it changes, so it gets its own back first.
void beforeActionWord(void *play) {
  if (ours != kDoActionNone && guest::read<uint16_t>(play, kPlayAButtonDoAction) == ours) {
    guest::write<uint16_t>(play, kPlayAButtonDoAction, kDoActionNone);
  }
  ours = kDoActionNone;
}

void afterActionWord(void *play) {
  if (guest::read<uint16_t>(play, kPlayAButtonDoAction) != kDoActionNone) {
    return;
  }
  ours = wordFor(play);
  guest::write<uint16_t>(play, kPlayAButtonDoAction, ours);
}

} // namespace z3dmods::mm3d
