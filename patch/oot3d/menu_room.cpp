#include "menu_room.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's, from hooks.s.
void drawMenuObjectGame(void *object);

namespace {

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
