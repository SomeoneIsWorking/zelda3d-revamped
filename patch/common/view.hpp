// How much of the plane around the top screen's 400x240 the picture shows: the window's own shape,
// wide or tall, which the app writes to the link block with what cutouts cover of it
// (tools/z3dmods/slot_link.py `view`, `view_safe`; docs/plans/0114). The game's buffers stay as
// they are: each game squeezes a picture as wide and as tall as the view into them, and the app
// shows it that much wider or taller. The 400x240 the game places things on, the canvas, lies in
// the view's middle, so a place outside it is negative or past its far edge.
//
// The app may write at any time; the view changes only between two pictures (nextPicture).
#pragma once

#include "slot_link.hpp"

namespace z3dmods {

inline constexpr float kCanvasWidth = 400.0F;
inline constexpr float kCanvasHeight = 240.0F;

// A way across and down.
struct Shift {
  float x = 0.0F;
  float y = 0.0F;

  [[nodiscard]] constexpr bool operator==(const Shift &other) const {
    return x == other.x && y == other.y;
  }
};

struct View {
  float width = kCanvasWidth;
  float height = kCanvasHeight;
  // What cutouts and system bars cover at each edge.
  float safeLeft = 0.0F;
  float safeTop = 0.0F;
  float safeRight = 0.0F;
  float safeBottom = 0.0F;

  // The view past the canvas at each side, and above and below it.
  [[nodiscard]] constexpr float marginX() const {
    return (width - kCanvasWidth) / 2.0F;
  }
  [[nodiscard]] constexpr float marginY() const {
    return (height - kCanvasHeight) / 2.0F;
  }
  // What a projection's across and down are scaled by, so that the view fills the game's buffer.
  [[nodiscard]] constexpr float squeezeX() const {
    return kCanvasWidth / width;
  }
  [[nodiscard]] constexpr float squeezeY() const {
    return kCanvasHeight / height;
  }
  // The scale at which the canvas's own shape covers the view.
  [[nodiscard]] constexpr float cover() const {
    const float across = width / kCanvasWidth;
    const float down = height / kCanvasHeight;
    return across > down ? across : down;
  }
  // The scene's scale. Down to 4:3 a tall view keeps the canvas's height of the scene and less at
  // the sides: rooms have no ceiling above it. A taller one shows more above and below, up to 1.6
  // times the canvas's height, and past that comes closer, or an upright phone's picture would be
  // mostly ground and sky.
  [[nodiscard]] constexpr float sceneScale() const {
    constexpr float kMostTrimmed = 1.25F;
    constexpr float kMostDown = 1.6F;
    const float tall = height / kCanvasHeight;
    const float trimmed = tall < kMostTrimmed ? tall : kMostTrimmed;
    const float closer = tall / kMostDown;
    return closer > trimmed ? closer : trimmed;
  }

  // What moves a thing in a corner of the canvas to that corner of the view, clear of what covers
  // it: outwards or not at all. The app does the same (app/src/game_screens.hpp cornerWindowRect).
  [[nodiscard]] constexpr float toLeft() const {
    return -outwards(marginX(), safeLeft);
  }
  [[nodiscard]] constexpr float toRight() const {
    return outwards(marginX(), safeRight);
  }
  [[nodiscard]] constexpr float toTop() const {
    return -outwards(marginY(), safeTop);
  }
  [[nodiscard]] constexpr float toFoot() const {
    return outwards(marginY(), safeBottom);
  }

private:
  static constexpr float outwards(float margin, float covered) {
    return margin > covered ? margin - covered : 0.0F;
  }
};

namespace view_detail {
inline constinit View shown;
} // namespace view_detail

// The view of the picture being made.
inline const View &view() {
  return view_detail::shown;
}

// Once a picture is done: the app is told the view it was made with, and the next one is made with
// the view asked for now.
inline void nextPicture() {
  volatile SlotLink &link = slotLink();
  View &shown = view_detail::shown;
  link.view_drawn[0] = shown.width;
  link.view_drawn[1] = shown.height;
  const float width = link.view[0];
  const float height = link.view[1];
  // An app that asks for none shows the canvas.
  const bool asked = width >= kCanvasWidth && height >= kCanvasHeight;
  shown = asked ? View{width,
                       height,
                       link.view_safe[0],
                       link.view_safe[1],
                       link.view_safe[2],
                       link.view_safe[3]}
                : View{};
}

} // namespace z3dmods
