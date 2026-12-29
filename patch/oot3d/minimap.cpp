#include "minimap.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Minimap_Draw, from hooks.s.
void drawMinimapGame();

namespace {

// Where the map's art ends, in the top screen's pixels.
inline constexpr float kRight = 392.0F;
// A mirrored map (Master Quest) ends this much further right than the game's table says.
inline constexpr float kMirroredPast = 8.0F;
// A layout's model, and a model's transform's x offset.
inline constexpr uint32_t kLayoutModel = 4;
inline constexpr uint32_t kOffsetX = kMenuBackdropTransform + 3 * sizeof(float);

// The right edge of the map on show in the game's place (decomp gMinimapWidths).
float edge() {
  const auto map = guest::read<int32_t>(kMinimap + kMinimapMap);
  if (guest::read<int32_t>(kMinimap + kMinimapSceneNum) >= kSceneHyruleField) {
    return guest::read<float>(kMinimapWidths + static_cast<uint32_t>(map) * sizeof(float));
  }
  const auto rooms =
      guest::read<uintptr_t>(kMinimapRoomWidths + static_cast<uint32_t>(map) * sizeof(uint32_t));
  return static_cast<float>(
      guest::read<int8_t>(rooms + guest::read<uint32_t>(kMinimap + kMinimapRoom)));
}

void moveModel(uintptr_t model, float x) {
  if (model != 0) {
    guest::write(model + kOffsetX, x);
  }
}

void moveLayout(uint32_t field, float x) {
  if (const auto layout = guest::read<uintptr_t>(kMinimap + field); layout != 0) {
    moveModel(guest::read<uintptr_t>(layout + kLayoutModel), x);
  }
}

} // namespace

float minimapShift() {
  if (guest::read<uintptr_t>(kMinimap + kMinimapLayout) == 0) {
    return 0.0F;
  }
  const bool mirrored = guest::read<uint8_t>(kSaveContext + kSaveMasterQuest) == 1;
  return kRight - edge() - (mirrored ? kMirroredPast : 0.0F);
}

// Minimap_Draw, overridden: the game's, its models moved across.
void drawMinimap() {
  const float shift = minimapShift();
  moveModel(guest::read<uintptr_t>(kMinimap + kMinimapModel), shift);
  moveLayout(kMinimapIcons, shift);
  moveLayout(kMinimapOtherIcons, shift);
  drawMinimapGame();
}

} // namespace z3dmods::oot3d
