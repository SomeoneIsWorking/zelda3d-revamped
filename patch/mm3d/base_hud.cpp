// The game's own A and B buttons on the top screen are hidden: the app's HUD draws them with their
// words, items and counts (hud.toml).
#include "../common/guest.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Actor_UpdateAll, from hooks.s.
void actorUpdateAllGame(void *play, void *actorCtx);

namespace {

constexpr uint32_t kHiddenButtons[] = {kPlayHudAActionButton, kPlayHudBActionButton};

void hideBaseHud() {
  auto *hud = guest::read<uint8_t *>(kUiCommonLayouts + kUiLayoutHud * sizeof(uint32_t));
  if (hud == nullptr) {
    return;
  }
  for (const uint32_t field : kHiddenButtons) {
    auto *button = guest::read<uint8_t *>(hud, field);
    if (button != nullptr) {
      ui::hide(button);
    }
  }
}

} // namespace

// Actor_UpdateAll, overridden: once a frame in play, the two buttons hidden before the game's update.
void updateActors(void *play, void *actorCtx) {
  hideBaseHud();
  actorUpdateAllGame(play, actorCtx);
}

} // namespace z3dmods::mm3d
