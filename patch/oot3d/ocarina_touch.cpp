// The ocarina's screen by touch. The game hit-tests its notes, its two buttons and its song list
// where the touch screen shows them; the player sees the page smaller, on the top screen
// (one_screen.cpp). The stylus, which is in the touch screen's pixels under the top screen's
// middle, goes back through that.
#include "ocarina_touch.hpp"

#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "game.hpp"
#include "ocarina_pages.hpp"
#include "slot_column.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

// The page that plays on the canvas, whose top right corner goes to the view's.
inline constexpr PagePlace kPlayPlace{280.0F, 8.0F, 0.35F};
inline constexpr float kSongListScale = 0.85F;
inline constexpr float kSongListTop = 18.0F;

// A play page target: the middle of where the page shows it, and of where the game tests it, in the
// page's pixels. The page shows X's note in Y's place and Y's in X's (ocarina_pages.cpp).
struct PlayTarget {
  float shownX;
  float shownY;
  float testedX;
  float testedY;
};
inline constexpr PlayTarget kPlayTargets[] = {
    {80.0F, 77.0F, 80.0F, 77.0F},     // L's note
    {244.0F, 77.0F, 244.0F, 77.0F},   // R's note
    {111.0F, 168.0F, 160.0F, 114.0F}, // X's note
    {160.0F, 114.0F, 111.0F, 168.0F}, // Y's note
    {209.0F, 168.0F, 209.0F, 168.0F}, // A's note
    {32.0F, 234.0F, 32.0F, 234.0F},   // away
    {290.0F, 221.0F, 290.0F, 221.0F}, // the song list
};
// The furthest a touch may be from a target's middle, in the page's pixels: 14 of the top
// screen's.
inline constexpr float kPlayReach = 40.0F;

constexpr float square(float value) {
  return value * value;
}

uint32_t pixel(float value) {
  return value > 0.0F ? static_cast<uint32_t>(value + 0.5F) : 0;
}

bool onPlayPage() {
  return ((kOcarinaScreenPlayStates >> guest::read<uint32_t>(kOcarinaScreenState)) & 1U) != 0;
}

PagePlace playPlace() {
  return {kPlayPlace.left + view().toRight(), kPlayPlace.top + view().toTop(), kPlayPlace.scale};
}

// In the middle of the space left of the slots' column.
PagePlace songListPlace() {
  return {(view().toLeft() + songListRight() - kSongListScale * kTouchWidth) / 2.0F, kSongListTop,
          kSongListScale};
}

StylusPoint playPagePoint(float topX, float topY) {
  const PagePlace place = playPlace();
  const float x = place.pageX(topX);
  const float y = place.pageY(topY);
  const PlayTarget *nearest = nullptr;
  float distance = square(kPlayReach);
  for (const PlayTarget &target : kPlayTargets) {
    const float away = square(target.shownX - x) + square(target.shownY - y);
    if (away < distance) {
      distance = away;
      nearest = &target;
    }
  }
  // Between the targets the page has nothing: its corner.
  return nearest != nullptr ? StylusPoint{pixel(nearest->testedX), pixel(nearest->testedY)}
                            : StylusPoint{0, 0};
}

StylusPoint songListPoint(float topX, float topY) {
  if (StylusPoint page{}; songListButton(topX, topY, page)) {
    return page;
  }
  const PagePlace list = songListPlace();
  return {pixel(list.pageX(topX)), pixel(list.pageY(topY))};
}

} // namespace

PagePlace ocarinaPlace() {
  return onPlayPage() ? playPlace() : songListPlace();
}

StylusPoint ocarinaPagePoint(const StylusPoint &stylus) {
  const PagePoint at = pressedAt(stylus);
  const float topX = at.x + kWideMargin;
  const float topY = at.y;
  switch (guest::read<int32_t>(kOcarinaScreenState)) {
  case kOcarinaScreenPlay:
  case kOcarinaScreenPlayLeave:
  case kOcarinaScreenPlayTurn:
    return playPagePoint(topX, topY);
  case kOcarinaScreenSongList:
  case kOcarinaScreenSongListLeave:
  case kOcarinaScreenSongListTurn:
    return songListPoint(topX, topY);
  default:
    return wholePageUp() ? onWholePage(stylus) : stylus;
  }
}

void touchPoint(uint16_t *x, uint16_t *y, uint8_t *held) {
  const StylusPoint point = ocarinaPagePoint({guest::read<uint16_t>(kTouchPoint + kTouchPointX),
                                              guest::read<uint16_t>(kTouchPoint + kTouchPointY)});
  *x = static_cast<uint16_t>(point.x);
  *y = static_cast<uint16_t>(point.y);
  *held = guest::read<uint8_t>(kTouchPoint + kTouchPointHeld);
}

} // namespace z3dmods::oot3d
