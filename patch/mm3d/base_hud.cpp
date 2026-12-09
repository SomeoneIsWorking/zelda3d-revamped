// The game's own A button on the top screen is hidden: the app's HUD draws the A button and its
// word (hud.toml).
#include "../common/guest.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Actor_UpdateAll, from hooks.s.
void actorUpdateAllGame(void *play, void *actorCtx);

namespace {

void hideBaseHud() {
  auto *hud = guest::read<uint8_t *>(kUiCommonLayouts + kUiLayoutHud * sizeof(uint32_t));
  if (hud == nullptr) {
    return;
  }
  auto *button = guest::read<uint8_t *>(hud, kPlayHudAActionButton);
  if (button != nullptr) {
    ui::hide(button);
  }
}

} // namespace

// Actor_UpdateAll, overridden: once a frame in play, the A button hidden before the game's update.
void updateActors(void *play, void *actorCtx) {
  hideBaseHud();
  actorUpdateAllGame(play, actorCtx);
}

} // namespace z3dmods::mm3d
