// The action button's word for unmasked Link with nothing else to do, standing or walking: the
// button calls Tatl out, and puts her away again. For the first this is a word of our own, which
// the app's HUD shows as a picture (hud.toml); for the second the game's Put Away, which it shows
// only after a while (decomp docs/hud.md "The A button's word"). Where a press would show nothing
// there is no word, and the HUD no button.
#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_TryTatl, from hooks.s.
uint32_t tatlButtonGame(void *player, void *play);

namespace {

// Above every word of the game's, whose own icon shows nothing for it. hud.toml has it too.
constexpr uint16_t kWordCallTatl = 60;
// From this on he holds a weapon, which the button puts away first.
constexpr int8_t kFirstWeapon = 3;

// The word shown in place of the game's, and the game's.
uint16_t ours = kDoActionNone;
uint16_t games = kDoActionNone;
// The action button came down to Tatl in this update: nothing before her would take it.
bool reached = false;

// What a press does now that came down to Tatl. While she hovers over something of the game's
// choosing, a sign or a person, it only turns over whether she comes back to Link afterwards, and
// nothing is seen of it.
uint16_t tatlWord(void *play, const void *player) {
  if (guest::read<const void *>(play, kPlayActorCtx + kActorCtxTatlHovers) != nullptr) {
    return kDoActionNone;
  }
  const bool out = (guest::read<uint32_t>(player, kPlayerStateFlags2) & kPlayerState2TatlOut) != 0;
  return out ? kDoActionPutAway : kWordCallTatl;
}

uint16_t wordFor(void *play, uint16_t word) {
  const void *const player = playerOf(play);
  if ((word != kDoActionNone && word != kDoActionPutAway) || player == nullptr ||
      guest::read<uint8_t>(player, kPlayerForm) != kPlayerFormHuman ||
      guest::read<int8_t>(player, kPlayerHeldItemAction) >= kFirstWeapon) {
    return word;
  }
  return reached && inPlainPlay(play) ? tatlWord(play, player) : kDoActionNone;
}

} // namespace

// Player_TryTatl, overridden (hooks.s): the last of what the action button does for Link where he
// stands or walks.
uint32_t tatlButton(void *player, void *play) {
  reached = true;
  return tatlButtonGame(player, play);
}

// The game writes its word only as it changes, so it gets its own back first.
void beforeActionWord(void *play) {
  if (ours != games && guest::read<uint16_t>(play, kPlayAButtonDoAction) == ours) {
    guest::write<uint16_t>(play, kPlayAButtonDoAction, games);
  }
  reached = false;
}

void afterActionWord(void *play) {
  games = guest::read<uint16_t>(play, kPlayAButtonDoAction);
  ours = wordFor(play, games);
  if (ours != games) {
    guest::write<uint16_t>(play, kPlayAButtonDoAction, ours);
  }
}

} // namespace z3dmods::mm3d
