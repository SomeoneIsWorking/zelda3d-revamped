// The room of the N64 game's pause menu (docs/plans/0155-n64-style-menus.md): four pages, each the
// wall of a square room, seen from its far side. A page is laid flat, 240 by 160 pixels, and its
// wall's matrix stands it in the room; every wall is seen through one projection, which leaves what
// is not on a wall as it was (one_screen.cpp).
#pragma once

#include "stylus.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The walls in the order the room turns to the right.
enum class RoomPage : uint8_t { Items, Map, Quest, Equipment };
inline constexpr uint8_t kRoomPages = 4;

inline constexpr float kRoomPageWidth = 240.0F;
inline constexpr float kRoomPageHeight = 160.0F;

// A scale of the touch screen's pixels, across and down, about a point.
struct ScreenScale {
  float across = 1.0F;
  float down = 1.0F;
  float aboutX = 0.0F;
  float aboutY = 0.0F;

  // The place that the scale puts at `x` or `y`.
  [[nodiscard]] float undoX(float x) const {
    return aboutX + (x - aboutX) / across;
  }
  [[nodiscard]] float undoY(float y) const {
    return aboutY + (y - aboutY) / down;
  }
};

// A layout's world matrix, the game's MTX34: three rows of four. It takes a place in the touch
// screen's pixels to one there with a depth, which roomProjection divides by.
struct WallMatrix {
  float rows[12];
};

class MenuRoom {
public:
  // Before the room is up: `page` stands before the eye.
  void face(RoomPage page) {
    page_ = page;
    from_ = page;
    step_ = kTurnSteps;
  }
  // Starts the turn to the page at the right, or the left.
  void turn(bool right);
  // One tick of the turn.
  void advance() {
    step_ += step_ < kTurnSteps ? 1 : 0;
  }
  [[nodiscard]] bool turning() const {
    return step_ < kTurnSteps;
  }
  // The page before the eye, or that the room turns to.
  [[nodiscard]] RoomPage page() const {
    return page_;
  }
  // Page `page`'s wall while `open` of the room is up, 0 to 1: the walls rise about their feet.
  // False where none of it is in view.
  bool wall(RoomPage page, float open, WallMatrix &matrix) const;
  // The place on the page before the eye, from its top left, of one on the canvas.
  static PagePoint onPage(const PagePoint &canvas);

private:
  // A turn's ticks, the N64 game's.
  static constexpr int32_t kTurnSteps = 16;
  RoomPage page_ = RoomPage::Items;
  RoomPage from_ = RoomPage::Items;
  int32_t step_ = kTurnSteps;
};

// `wall` for what is drawn at `placing`'s scale on it, as the game's map screen is.
WallMatrix placedOn(const WallMatrix &wall, const ScreenScale &placing);

// While one lives, every object of the menus that is drawn, the game's own too, stands on `wall`;
// null for flat.
class OnWall {
public:
  explicit OnWall(const WallMatrix *wall);
  ~OnWall();
  OnWall(const OnWall &) = delete;
  OnWall &operator=(const OnWall &) = delete;
  OnWall(OnWall &&) = delete;
  OnWall &operator=(OnWall &&) = delete;
};

// MenuBackdrop_Draw, overridden: each of the menus' objects drawn, on the wall it stands on.
void drawMenuObject(void *object);

// Gives the touch screen's projection, 4 by 4 by rows, the room's depth.
void roomProjection(float *projection);

} // namespace z3dmods::oot3d
