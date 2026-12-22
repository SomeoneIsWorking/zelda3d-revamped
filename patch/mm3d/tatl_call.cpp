// Tatl's call answered by the look button (R3 and F, the pad's ZL), as Navi's is in Ocarina of Time
// 3D: the game answers it on the D-pad's Right alone (decomp docs/hud.md "Tatl's call"), and the
// D-pad is item slots. The app's HUD shows her over the button meanwhile (hud.toml).
#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// A press of the look while she calls is the D-pad's Right instead; in first person and in the
// pictograph box's view it still leaves the view.
void updateTatlCall(void *play) {
  const auto pressed = guest::read<uint32_t>(play, kPlayInputPressed);
  if ((pressed & kButtonZL) == 0 ||
      guest::read<int16_t>(play, kPlayTatlCalling) == static_cast<int16_t>(kTatlCallNone) ||
      guest::read<int16_t>(kPictographOn) != 0 || !inPlainPlay(play)) {
    return;
  }
  const void *player = playerOf(play);
  if (player == nullptr || guest::read<uint8_t>(player, kPlayerViewMode) != kPlayerViewNone) {
    return;
  }
  guest::write<uint32_t>(play, kPlayInputPressed, (pressed & ~kButtonZL) | kButtonRight);
  // Project Restoration makes the touch screen's View of ZL before the play state's update.
  auto *touch = reinterpret_cast<volatile uint8_t *>(kTouchButtonsPressed);
  *touch = *touch & static_cast<uint8_t>(~kTouchButtonPictograph);
}

} // namespace z3dmods::mm3d
