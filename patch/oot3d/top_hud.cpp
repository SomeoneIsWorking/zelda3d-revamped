// The game's own B button on the top screen (the bow while mounted, a minigame's item): ours shows
// it (hud.toml), so its ring stays off the screen and its item and count are not drawn (decomp
// docs/hud.md).
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's TopHud_UpdateButtons and HudItemButtons_Draw, from hooks.s.
void topHudButtonsGame();
void itemButtonsDrawGame(void *buttons);

namespace {

using SetOffsetsFn = void (*)(void *batch, const float *offsets, int32_t count, int32_t first);

} // namespace

// TopHud_UpdateButtons, overridden: the game's, then the ring where it puts it with no B button.
void updateTopHudButtons() {
  topHudButtonsGame();
  const float hidden[] = {kTopHudBRingHiddenX, kTopHudBRingHiddenY};
  guest::function<SetOffsetsFn>(kQuadBatchSetOffsets)(guest::read<void *>(kTopHud + kTopHudQuads),
                                                      hidden, 1, kTopHudQuadBRing);
}

// HudItemButtons_Draw, overridden: every set of item buttons but the top screen's B button.
void drawItemButtons(void *buttons) {
  if (buttons != guest::read<void *>(kTopHud + kTopHudBButton)) {
    itemButtonsDrawGame(buttons);
  }
}

} // namespace z3dmods::oot3d
