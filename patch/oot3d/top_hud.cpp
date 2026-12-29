// The game's own A and B buttons on the top screen (A's ring, letter and word; B's ring, item and
// count, the bow while mounted or a minigame's item): ours show them (hud.toml), so the game's stay
// off the screen (decomp docs/hud.md). The map's markers go with the map (minimap.hpp).
#include "../common/guest.hpp"
#include "menu_quads.hpp"
#include "minimap.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's TopHud_UpdateButtons and HudItemButtons_Draw, from hooks.s.
void topHudButtonsGame();
void itemButtonsDrawGame(void *buttons);

namespace {

using SetOffsetsFn = void (*)(void *batch, const float *offsets, int32_t count, int32_t first);

void moveQuad(int32_t quad, float x, float y) {
  const float offset[] = {x, y};
  guest::function<SetOffsetsFn>(kQuadBatchSetOffsets)(guest::read<void *>(kTopHud + kTopHudQuads),
                                                      offset, 1, quad);
}

// The word that blinks at the foot rests just past the canvas's right edge, which a wide view
// shows.
void parkBlinkingWord() {
  const auto quads = guest::read<uintptr_t>(kTopHud + kTopHudQuads);
  const auto left = guest::read<float>(guest::read<uintptr_t>(quads + kQuadBatchCorners) +
                                       kTopHudQuadBlinking * kQuadCornersSize);
  moveQuad(kTopHudQuadBlinking, left >= kTopWidth ? kOffScreen : 0.0F, 0.0F);
}

} // namespace

// TopHud_UpdateButtons, overridden: the game's, then its buttons off the screen. The place it gives
// B's ring with no B button is past the canvas alone.
void updateTopHudButtons() {
  topHudButtonsGame();
  constexpr int32_t kButtons[] = {kTopHudQuadA, kTopHudQuadALabel, kTopHudQuadBRing};
  for (const int32_t quad : kButtons) {
    moveQuad(quad, kOffScreen, 0.0F);
  }
  parkBlinkingWord();
  const Shift shift = minimapShift();
  moveQuad(kTopHudQuadPlayer, shift.x, shift.y);
  moveQuad(kTopHudQuadEntrance, shift.x, shift.y);
}

// HudItemButtons_Draw, overridden: every set of item buttons but the top screen's B button.
void drawItemButtons(void *buttons) {
  if (buttons != guest::read<void *>(kTopHud + kTopHudBButton)) {
    itemButtonsDrawGame(buttons);
  }
}

} // namespace z3dmods::oot3d
