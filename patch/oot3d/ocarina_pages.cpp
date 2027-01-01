// The ocarina out in play: the app draws its screen (app/src/ocarina_screen.hpp), so the
// game's two pages stay on its unseen touch screen (one_screen.cpp) and take no stylus
// (stylus.cpp), and the pad plays it as it lies on an Xbox pad: B is the note the game has on A,
// and A, Start and Select put it away as the game's B does.
#include "ocarina_pages.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's TopHud_Draw, from hooks.s.
void topHudGame(void *state);

bool ocarinaOut() {
  return guest::read<int32_t>(kOcarinaScreenState) != kOcarinaScreenClosed;
}

OcarinaState ocarinaState(void *play) {
  if (!ocarinaOut()) {
    return OcarinaState::Away;
  }
  if (guest::read<int32_t>(kOcarinaScreenState) != kOcarinaScreenPlay ||
      guest::read<uint8_t>(kAudioOcarinaInputEnabled) != 1) {
    return OcarinaState::Heard;
  }
  return guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0 ? OcarinaState::Asked
                                                                   : OcarinaState::Free;
}

uint32_t asNotes(uint32_t pad) {
  constexpr auto kBoth = static_cast<uint32_t>(kButtonA | kButtonB);
  uint32_t notes = pad & ~kBoth;
  notes |= (pad & kButtonB) != 0 ? kButtonA : 0;
  notes |= (pad & kButtonA) != 0 ? kButtonB : 0;
  return notes;
}

void updateOcarinaPad(void *play) {
  if (!ocarinaOut()) {
    return;
  }
  changePlayInput(play, [](uint32_t pad) -> uint32_t {
    return (pad & (kButtonStart | kButtonSelect)) != 0 ? kButtonB : asNotes(pad);
  });
}

// TopHud_Draw, overridden: the game's without its A button's ring.
void drawTopHud(void *state) {
  guest::write<uint8_t>(kTopHud + kTopHudDrawNode78, 0);
  if (!roomUp()) {
    topHudGame(state);
  }
}

} // namespace z3dmods::oot3d
