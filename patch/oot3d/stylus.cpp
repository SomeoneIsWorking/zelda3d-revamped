#include "stylus.hpp"

#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "game.hpp"
#include "menu_quads.hpp"
#include "ocarina_pages.hpp"
#include "one_screen.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

// Every page has BACK here on the touch screen, 56 by 36, and draws it kWideMargin further left.
inline constexpr float kBackRight = 56.0F;
inline constexpr float kBackTop = 206.0F;
// The page's own corner, which has nothing.
inline constexpr StylusPoint kNothing{0, 0};

float within(float value, float low, float high) {
  return value < low ? low : value > high ? high : value;
}

// Whether `at` is on the canvas's BACK, drawn up to `right`; below it too, on what a cutout covers.
bool onBack(const PagePoint &at, float right) {
  return at.x >= -kWideMargin && at.x < right && at.y >= kBackTop;
}

} // namespace

PagePoint pressedAt(const StylusPoint &stylus) {
  // The app keeps the game's point at most this far inside the edge the press is past.
  constexpr float kInset = 7.0F;
  const volatile SlotLink &link = slotLink();
  const PagePoint told{link.stylus[0], link.stylus[1]};
  const PagePoint own{static_cast<float>(stylus.x), static_cast<float>(stylus.y)};
  const auto near = [](float place, float point, float side) {
    const float away = within(place, 0.0F, side - 1.0F) - point;
    return away <= kInset && away >= -kInset;
  };
  return near(told.x, own.x, kTouchWidth) && near(told.y, own.y, kTouchHeight) ? told : own;
}

StylusPoint onWholePage(const StylusPoint &stylus) {
  const Shift shift{view().toLeft(), view().toFoot()};
  const PagePoint at = pressedAt(stylus);
  const bool onCanvas = at.x >= -kWideMargin && at.x < kTouchWidth + kWideMargin && at.y >= 0.0F &&
                        at.y < kTouchHeight;
  if (shift == Shift{}) {
    return onCanvas ? stylus : kNothing;
  }
  const PagePoint moved{at.x - shift.x, at.y - shift.y};
  if (onBack(moved, kBackRight - kWideMargin)) {
    constexpr float kIn = 8.0F;
    return {static_cast<uint32_t>(within(moved.x, kIn, kTouchWidth)),
            static_cast<uint32_t>(within(moved.y, 0.0F, kTouchHeight - kIn))};
  }
  return onCanvas && !onBack(at, kBackRight) ? stylus : kNothing;
}

StylusPoint onPage(const StylusPoint &stylus) {
  if (ocarinaOut()) {
    return kNothing;
  }
  return wholePageUp() ? onWholePage(stylus) : stylus;
}

void touchPoint(uint16_t *x, uint16_t *y, uint8_t *held) {
  const StylusPoint point = onPage({guest::read<uint16_t>(kTouchPoint + kTouchPointX),
                                    guest::read<uint16_t>(kTouchPoint + kTouchPointY)});
  *x = static_cast<uint16_t>(point.x);
  *y = static_cast<uint16_t>(point.y);
  *held = ocarinaOut() ? uint8_t{0} : guest::read<uint8_t>(kTouchPoint + kTouchPointHeld);
}

// BossGallery_Update's own read of the stylus, from hooks.s boss_gallery_stylus.
void bossGalleryStylus(uintptr_t held) {
  auto *point = reinterpret_cast<int32_t *>(held + sizeof(uint32_t));
  const PagePoint at =
      pressedAt({static_cast<uint32_t>(point[0]), static_cast<uint32_t>(point[1])});
  point[0] = static_cast<int32_t>(at.x);
  point[1] = static_cast<int32_t>(at.y);
}

} // namespace z3dmods::oot3d
