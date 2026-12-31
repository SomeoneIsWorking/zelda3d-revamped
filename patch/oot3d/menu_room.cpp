#include "menu_room.hpp"

#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "game.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's, from hooks.s.
void drawMenuObjectGame(void *object);

namespace {

// The room's measures, the N64 game's: a wall's scale and its distance from the room's middle, and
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

// From the room's middle to page `page`'s wall.
Flat towards(RoomPage page) {
  constexpr Flat kWays[kRoomPages] = {{0.0F, -1.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}, {-1.0F, 0.0F}};
  return kWays[static_cast<uint8_t>(page)];
}

float inverseRoot(float value) {
  float root = 0.0F;
  __asm__("vsqrt.f32 %0, %1" : "=t"(root) : "t"(value));
  return 1.0F / root;
}

// Sine and cosine of 0 to kShutPitch, by their series.
void sineCosine(float angle, float &sine, float &cosine) {
  const float square = angle * angle;
  sine = angle * (1.0F - square / 6.0F * (1.0F - square / 20.0F * (1.0F - square / 42.0F)));
  cosine = 1.0F - square / 2.0F *
                      (1.0F - square / 12.0F * (1.0F - square / 30.0F * (1.0F - square / 56.0F)));
}

RoomPage beside(RoomPage page, bool right) {
  const int step = right ? 1 : kRoomPages - 1;
  return static_cast<RoomPage>((static_cast<uint8_t>(page) + step) % kRoomPages);
}

constinit const WallMatrix *standing = nullptr;

} // namespace

OnWall::OnWall(const WallMatrix *wall) {
  standing = wall;
}

OnWall::~OnWall() {
  standing = nullptr;
}

void drawMenuObject(void *object) {
  if (standing == nullptr) {
    drawMenuObjectGame(object);
    return;
  }
  constexpr int kColumns = 4;
  constexpr int kFloats = 12;
  auto *transform =
      reinterpret_cast<volatile float *>(static_cast<uint8_t *>(object) + kMenuBackdropTransform);
  float own[kFloats];
  for (int i = 0; i < kFloats; ++i) {
    own[i] = transform[i];
  }
  for (int i = 0; i < kFloats; ++i) {
    const float *row = standing->rows + i / kColumns * kColumns;
    const int column = i % kColumns;
    transform[i] = row[0] * own[column] + row[1] * own[kColumns + column] +
                   row[2] * own[2 * kColumns + column] +
                   (column == kColumns - 1 ? row[kColumns - 1] : 0.0F);
  }
  drawMenuObjectGame(object);
  for (int i = 0; i < kFloats; ++i) {
    transform[i] = own[i];
  }
}

void MenuRoom::turn(bool right) {
  from_ = page_;
  page_ = beside(page_, right);
  step_ = 0;
}

PagePoint MenuRoom::onPage(const PagePoint &canvas) {
  constexpr float kPixels = kPageScale * kFocal / kFlatDistance;
  return {(canvas.x - kCanvasWidth / 2.0F) / kPixels + kRoomPageWidth / 2.0F,
          (canvas.y - kCanvasHeight / 2.0F) / kPixels + kRoomPageHeight / 2.0F};
}

WallMatrix placedOn(const WallMatrix &wall, const ScreenScale &placing) {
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

bool MenuRoom::wall(RoomPage page, float open, WallMatrix &matrix) const {
  // The eye goes straight from one page's place to the next's and looks at the middle throughout.
  const float gone = static_cast<float>(step_) / static_cast<float>(kTurnSteps);
  const Flat from = towards(from_);
  const Flat to = towards(page_);
  const Flat look{from.x + (to.x - from.x) * gone, from.z + (to.z - from.z) * gone};
  const float unit = inverseRoot(look.x * look.x + look.z * look.z);
  const Flat ahead{look.x * unit, look.z * unit};
  const Flat side{-ahead.z, ahead.x};
  const Flat back = towards(page);
  const Flat along{-back.z, back.x};
  float sine = 0.0F;
  float cosine = 1.0F;
  sineCosine(kShutPitch * (1.0F - open), sine, cosine);
  // A place (x, y) in the touch screen's pixels lies on the page at `across` of its middle and
  // `up` of its foot; the page's top left is the canvas's, kWideMargin left of the touch screen's.
  // In the room it is at back * (kWallDistance + up * sine) + along * across, `up` * cosine high.
  constexpr float kAcrossMiddle = kRoomPageWidth / 2.0F - kWideMargin;
  constexpr float kFoot = kRoomPageHeight * kPageScale / 2.0F;
  const float eyeAhead = (look.x * ahead.x + look.z * ahead.z) * kEyeDistance;
  const float backSide = back.x * side.x + back.z * side.z;
  const float backAhead = back.x * ahead.x + back.z * ahead.z;
  const float alongSide = along.x * side.x + along.z * side.z;
  const float alongAhead = along.x * ahead.x + along.z * ahead.z;
  // Each row, of x, of y, of depth (0, a layout is flat) and alone: the view's side and depth, and
  // its down, over the flat distance, in the touch screen's pixels.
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
  matrix.rows[3] += kTouchWidth / 2.0F;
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
    return matrix.rows[0] * x + matrix.rows[1] * kRoomPageHeight + matrix.rows[3] -
           kTouchWidth / 2.0F;
  };
  float leftDistance = 0.0F;
  float rightDistance = 0.0F;
  const float left = place(-kWideMargin, leftDistance);
  const float right = place(kRoomPageWidth - kWideMargin, rightDistance);
  constexpr float kBehind = kNearest / kFlatDistance;
  if (leftDistance < kBehind && rightDistance < kBehind) {
    return false;
  }
  const float half = view().width / 2.0F;
  return !(left > half * leftDistance && right > half * rightDistance) &&
         !(left < -half * leftDistance && right < -half * rightDistance);
}

void roomProjection(float *projection) {
  constexpr int kRow = 4;
  constexpr int kClipZ = 2 * kRow;
  constexpr int kClipW = 3 * kRow;
  // The divisor 1 and the depth more; the depth buffer is not asked, so all of it lies midway.
  constexpr float kMidway = -0.5F;
  projection[kClipW + 2] = 1.0F;
  for (int i = 0; i < kRow; ++i) {
    projection[kClipZ + i] = projection[kClipW + i] * kMidway;
  }
}

} // namespace z3dmods::oot3d
