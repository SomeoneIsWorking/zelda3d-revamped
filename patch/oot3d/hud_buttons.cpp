// The buttons of the touch screen's HUD on the pad: Up is Items, Down Gear, Right the ocarina, Left
// View and Select the Map, and Select closes a screen that is up as B does; Start opens the system
// screen in the game itself. A press answers the
// stylus's hit tests of its button, down in one update and lifted in the next, so when a button may
// be used stays the game's own rule (decomp docs/hud.md "The touch screen's buttons").
#include "hud_buttons.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {
namespace {

// Touch_InRect's phases: the stylus come down and lifted.
inline constexpr int kPhaseDown = 1;
inline constexpr int kPhaseLifted = 2;

struct HudButton {
  uint32_t pad;
  uint32_t heldState;
  Rect rect;
};
inline constexpr Rect tab(int32_t x) {
  return {x, kHudTabTouchY, kHudTabTouchWidth, kHudTabTouchHeight};
}
inline constexpr Rect corner(int32_t y) {
  return {0, y, kHudCornerTouchSide, kHudCornerTouchSide};
}
inline constexpr HudButton kButtons[] = {
    {kButtonUp, kHudStateItemsHeld, tab(kHudItemsTouchX)},
    {kButtonDown, kHudStateGearHeld, tab(kHudGearTouchX)},
    {kButtonSelect, kHudStateMapHeld, tab(kHudMapTouchX)},
    {kButtonRight, kHudStateOcarinaHeld, corner(kHudOcarinaTouchY)},
    {kButtonLeft, kHudStateView, corner(kHudViewTouchY)},
};
inline constexpr uint32_t kDirections = kButtonUp | kButtonDown | kButtonLeft | kButtonRight;
// A press the game has not taken in this many updates is refused.
inline constexpr uint32_t kTries = 2;

uint32_t hudState() {
  return guest::read<uint32_t>(kHud + kHudState);
}

bool same(const Rect &a, const Rect &b) {
  return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

class HudButtons {
public:
  void update(void *play) {
    const auto held = guest::read<uint32_t>(play, kPlayInputHeld);
    const uint32_t pressed = held & ~held_;
    held_ = held;
    const uint32_t state = hudState();
    if (asked_ != nullptr &&
        (state == kHudStateGameplay ? tries_-- == 0 : state != asked_->heldState)) {
      asked_ = nullptr;
    }
    if (state == kHudStateCovered &&
        guest::read<int32_t>(kOcarinaScreenState) == kOcarinaScreenClosed) {
      closeWithSelect(play);
    }
    if (state != kHudStateGameplay) {
      return;
    }
    // Up is the pad's Start in play, which a skip reads once the game has run (scene_skip.cpp).
    if (sceneSkippable(play)) {
      return;
    }
    // The game's own use of the D-pad here is the minimap's switch.
    changePlayInput(play, [](uint32_t pad) {
      return pad & ~kDirections;
    });
    if (textUp()) {
      return;
    }
    for (const HudButton &button : kButtons) {
      if ((pressed & button.pad) != 0) {
        asked_ = &button;
        tries_ = kTries;
        return;
      }
    }
  }

  bool answers(const Rect &asked, int phase) {
    if (asked_ == nullptr || !same(asked, asked_->rect)) {
      return false;
    }
    if (phase == kPhaseDown) {
      return hudState() == kHudStateGameplay;
    }
    if (phase != kPhaseLifted || hudState() != asked_->heldState) {
      return false;
    }
    asked_ = nullptr;
    return true;
  }

private:
  static void closeWithSelect(void *play) {
    changePlayInput(play, [](uint32_t pad) {
      return (pad & kButtonSelect) != 0 ? (pad & ~kButtonSelect) | kButtonB : pad;
    });
  }

  const HudButton *asked_ = nullptr;
  uint32_t held_ = 0;
  uint32_t tries_ = 0;
};

constinit HudButtons hudButtons;

} // namespace

void updateHudButtons(void *play) {
  hudButtons.update(play);
}

bool hudButtonAnswers(const Rect &asked, int phase) {
  return hudButtons.answers(asked, phase);
}

// PadMgr_FoldSelect, overridden: the game turns Select into Start as it reads the pad; here Select
// is a button of its own.
void foldSelect() {
}

} // namespace z3dmods::oot3d
