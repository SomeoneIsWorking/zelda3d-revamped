// The room of the N64 games' pause menus (docs/plans/0155-n64-style-menus.md): four pages, each the
// wall of a square room, seen from its far side. A page is laid flat, 240 by 160 pixels, and its
// wall's matrix stands it in the room; every wall is seen through one projection, whose divisor is
// 1 and the depth more, which leaves what is not on a wall as it was. How a matrix reaches what is
// drawn, and the projection, are each game's.
#pragma once

#include "view.hpp"

#include <stdint.h>

namespace z3dmods {

inline constexpr uint8_t kRoomPages = 4;
inline constexpr float kRoomPageWidth = 240.0F;
inline constexpr float kRoomPageHeight = 160.0F;

// A scale of a screen's pixels, across and down, about a point.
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

// A layout's world matrix, the games' MTX34: three rows of four. It takes a place in the screen's
// pixels to one there with a depth.
struct WallMatrix {
  float rows[12];
};

// `wall` for what is drawn at `placing`'s scale on it, as a game's map screen is.
inline WallMatrix placedOn(const WallMatrix &wall, const ScreenScale &placing) {
  WallMatrix out = wall;
  for (int row = 0; row < 3; ++row) {
    float *line = out.rows + row * 4;
    line[3] += line[0] * placing.aboutX * (1.0F - placing.across) +
               line[1] * placing.aboutY * (1.0F - placing.down);
    line[0] *= placing.across;
    line[1] *= placing.down;
  }
  return out;
}

namespace room {

// The room's measures, the N64 games': a wall's scale and its distance from the room's middle, and
// the eye's on the far side of it.
inline constexpr float kPageScale = 0.78F;
inline constexpr float kWallDistance = 93.55F;
inline constexpr float kEyeDistance = 64.0F;
inline constexpr float kFlatDistance = kWallDistance + kEyeDistance;
// The canvas's pixels a unit at distance 1, seen 60 degrees high: 120 / tan(30 degrees).
inline constexpr float kFocal = 207.846F;
// How far the walls lie back about their feet while the room is shut, in radians.
inline constexpr float kShutPitch = 1.6F;
// Nearer than this is behind the eye.
inline constexpr float kNearest = 1.0F;

struct Flat {
  float x;
  float z;
};

// From the room's middle to wall `index`.
constexpr Flat towards(uint8_t index) {
  constexpr Flat kWays[kRoomPages] = {{0.0F, -1.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}, {-1.0F, 0.0F}};
  return kWays[index];
}

inline float inverseRoot(float value) {
  float root = 0.0F;
  __asm__("vsqrt.f32 %0, %1" : "=t"(root) : "t"(value));
  return 1.0F / root;
}

// Sine and cosine of 0 to kShutPitch, by their series.
inline void sineCosine(float angle, float &sine, float &cosine) {
  const float square = angle * angle;
  sine = angle * (1.0F - square / 6.0F * (1.0F - square / 20.0F * (1.0F - square / 42.0F)));
  cosine = 1.0F - square / 2.0F *
                      (1.0F - square / 12.0F * (1.0F - square / 30.0F * (1.0F - square / 56.0F)));
}

} // namespace room

struct RoomPoint {
  float x;
  float y;
};

// The room and its turn. `Page` numbers the walls in the order the room turns to the right;
// `kMargin` is how far the canvas goes on left of the pixels the matrices are for.
template <typename Page, int kMargin> class MenuRoom {
public:
  // Before the room is up: `page` stands before the eye.
  void face(Page page) {
    page_ = page;
    from_ = page;
    step_ = kTurnSteps;
  }
  // Starts the turn to the page at the right, or the left.
  void turn(bool right) {
    from_ = page_;
    const int step = right ? 1 : kRoomPages - 1;
    page_ = static_cast<Page>((static_cast<uint8_t>(page_) + step) % kRoomPages);
    step_ = 0;
  }
  // One tick of the turn.
  void advance() {
    step_ += step_ < kTurnSteps ? 1 : 0;
  }
  [[nodiscard]] bool turning() const {
    return step_ < kTurnSteps;
  }
  // The page before the eye, or that the room turns to.
  [[nodiscard]] Page page() const {
    return page_;
  }

  // The place on the page before the eye, from its top left, of one on the canvas.
  static RoomPoint onPage(float x, float y) {
    constexpr float kPixels = room::kPageScale * room::kFocal / room::kFlatDistance;
    return {(x - kCanvasWidth / 2.0F) / kPixels + kRoomPageWidth / 2.0F,
            (y - kCanvasHeight / 2.0F) / kPixels + kRoomPageHeight / 2.0F};
  }

  // The place on the canvas of one on the page before the eye.
  static RoomPoint onCanvas(float x, float y) {
    constexpr float kPixels = room::kPageScale * room::kFocal / room::kFlatDistance;
    return {(x - kRoomPageWidth / 2.0F) * kPixels + kCanvasWidth / 2.0F,
            (y - kRoomPageHeight / 2.0F) * kPixels + kCanvasHeight / 2.0F};
  }

  // Page `page`'s wall while `open` of the room is up, 0 to 1: the walls rise about their feet.
  // False where none of it is in view.
  bool wall(Page page, float open, WallMatrix &matrix) const {
    using namespace room;
    constexpr auto kLeft = static_cast<float>(-kMargin);
    constexpr float kMiddle = kCanvasWidth / 2.0F + kLeft;
    // The eye goes straight from one page's place to the next's and looks at the middle throughout.
    const float gone = static_cast<float>(step_) / static_cast<float>(kTurnSteps);
    const Flat from = towards(static_cast<uint8_t>(from_));
    const Flat to = towards(static_cast<uint8_t>(page_));
    const Flat look{from.x + (to.x - from.x) * gone, from.z + (to.z - from.z) * gone};
    const float unit = inverseRoot(look.x * look.x + look.z * look.z);
    const Flat ahead{look.x * unit, look.z * unit};
    const Flat side{-ahead.z, ahead.x};
    const Flat back = towards(static_cast<uint8_t>(page));
    const Flat along{-back.z, back.x};
    float sine = 0.0F;
    float cosine = 1.0F;
    sineCosine(kShutPitch * (1.0F - open), sine, cosine);
    // A place (x, y) lies on the page at `across` of its middle and `up` of its foot; the page's
    // top left is the canvas's. In the room it is at back * (kWallDistance + up * sine) + along *
    // across, `up` * cosine high.
    constexpr float kAcrossMiddle = kRoomPageWidth / 2.0F + kLeft;
    constexpr float kFoot = kRoomPageHeight * kPageScale / 2.0F;
    const float eyeAhead = (look.x * ahead.x + look.z * ahead.z) * kEyeDistance;
    const float backSide = back.x * side.x + back.z * side.z;
    const float backAhead = back.x * ahead.x + back.z * ahead.z;
    const float alongSide = along.x * side.x + along.z * side.z;
    const float alongAhead = along.x * ahead.x + along.z * ahead.z;
    // Each row, of x, of y, of depth (0, a layout is flat) and alone: the view's side and depth,
    // and its down, over the flat distance, in the screen's pixels.
    constexpr float kPixels = kFocal / kFlatDistance;
    const auto row = [&](float *out, float alongPart, float backPart, float alone, float scale) {
      out[0] = alongPart * kPageScale * scale;
      out[1] = -backPart * sine * kPageScale * scale;
      out[2] = 0.0F;
      out[3] = (backPart * (kWallDistance + kRoomPageHeight * kPageScale * sine) -
                alongPart * kAcrossMiddle * kPageScale + alone) *
               scale;
    };
    row(matrix.rows, alongSide, backSide, 0.0F, kPixels);
    matrix.rows[3] += kMiddle;
    float *down = matrix.rows + 4;
    down[0] = 0.0F;
    down[1] = cosine * kPageScale * kPixels;
    down[2] = 0.0F;
    down[3] = (kFoot - kRoomPageHeight * kPageScale * cosine) * kPixels + kCanvasHeight / 2.0F;
    float *depth = matrix.rows + 8;
    row(depth, alongAhead, backAhead, eyeAhead, 1.0F / kFlatDistance);
    depth[3] -= 1.0F;

    // In view: part of its foot's line, before the eye, is between the view's sides.
    const auto place = [&](float x, float &distance) {
      distance = depth[0] * x + depth[1] * kRoomPageHeight + depth[3] + 1.0F;
      return matrix.rows[0] * x + matrix.rows[1] * kRoomPageHeight + matrix.rows[3] - kMiddle;
    };
    float leftDistance = 0.0F;
    float rightDistance = 0.0F;
    const float left = place(kLeft, leftDistance);
    const float right = place(kLeft + kRoomPageWidth, rightDistance);
    constexpr float kBehind = kNearest / kFlatDistance;
    if (leftDistance < kBehind && rightDistance < kBehind) {
      return false;
    }
    const float half = view().width / 2.0F;
    return !(left > half * leftDistance && right > half * rightDistance) &&
           !(left < -half * leftDistance && right < -half * rightDistance);
  }

private:
  // A turn's ticks, the N64 games'.
  static constexpr int32_t kTurnSteps = 16;
  Page page_{};
  Page from_{};
  int32_t step_ = kTurnSteps;
};

} // namespace z3dmods
