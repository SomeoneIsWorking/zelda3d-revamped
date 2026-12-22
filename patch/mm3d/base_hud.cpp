// The game's own A and B buttons and Tatl's prompt on the top screen are hidden: the app's HUD
// draws them with their words, items and counts (hud.toml).
#include "../common/guest.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Actor_UpdateAll, from hooks.s.
void actorUpdateAllGame(void *play, void *actorCtx);

namespace {

constexpr uint32_t kHiddenWidgets[] = {kPlayHudAActionButton, kPlayHudChatAlert};
constexpr float kOffScreen = 1000.0F;

void hideBaseHud() {
  auto *hud = guest::read<uint8_t *>(kUiCommonLayouts + kUiLayoutHud * sizeof(uint32_t));
  if (hud == nullptr) {
    return;
  }
  for (const uint32_t field : kHiddenWidgets) {
    auto *widget = guest::read<uint8_t *>(hud, field);
    if (widget != nullptr) {
      ui::hide(widget);
    }
  }
  // The game shows B again every frame an item is on it (decomp docs/hud.md); nothing of the game's
  // places its icon's layout.
  auto *bIcon = guest::read<uint8_t *>(hud, kPlayHudBActionIcon);
  if (bIcon != nullptr) {
    ui::moveY(ui::root(bIcon), kOffScreen);
  }
}

} // namespace

// Actor_UpdateAll, overridden: once a frame in play, the widgets hidden before the game's update.
void updateActors(void *play, void *actorCtx) {
  hideBaseHud();
  actorUpdateAllGame(play, actorCtx);
}

} // namespace z3dmods::mm3d
