#include "minimap.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "prompts.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Minimap_Draw, from hooks.s.
void drawMinimapGame();

namespace {

// Where the map's art ends on the canvas, which goes to the view's corner.
inline constexpr float kRight = 392.0F;
// By touch the thumb's buttons have that corner, and the map stands under the hearts and magic: its
// right edge there, and how far up from its own place.
inline constexpr float kTouchRight = 92.0F;
inline constexpr float kTouchUp = -124.0F;
// A mirrored map (Master Quest) ends this much further right than the game's table says.
inline constexpr float kMirroredPast = 8.0F;
// A layout's model, and a model's transform's x and y offsets.
inline constexpr uint32_t kLayoutModel = 4;
inline constexpr uint32_t kOffsetX = kMenuBackdropTransform + 3 * sizeof(float);
inline constexpr uint32_t kOffsetY = kMenuBackdropTransform + 7 * sizeof(float);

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

void moveModel(uintptr_t model, const Shift &shift) {
  if (model != 0) {
    guest::write(model + kOffsetX, shift.x);
    guest::write(model + kOffsetY, shift.y);
  }
}

void moveLayout(uint32_t field, const Shift &shift) {
  if (const auto layout = guest::read<uintptr_t>(kMinimap + field); layout != 0) {
    moveModel(guest::read<uintptr_t>(layout + kLayoutModel), shift);
  }
}

} // namespace

Shift minimapShift() {
  if (guest::read<uintptr_t>(kMinimap + kMinimapLayout) == 0) {
    return {};
  }
  const bool mirrored = guest::read<uint8_t>(kSaveContext + kSaveMasterQuest) == 1;
  if (deviceInUse() == HostDevice::Touch) {
    return {kTouchRight - edge() - (mirrored ? kMirroredPast : 0.0F) + view().toLeft(),
            kTouchUp + view().toTop()};
  }
  return {kRight - edge() - (mirrored ? kMirroredPast : 0.0F) + view().toRight(), view().toFoot()};
}

// Minimap_Draw, overridden: the game's, its models moved.
void drawMinimap() {
  const Shift shift = minimapShift();
  moveModel(guest::read<uintptr_t>(kMinimap + kMinimapModel), shift);
  moveLayout(kMinimapIcons, shift);
  moveLayout(kMinimapOtherIcons, shift);
  drawMinimapGame();
}

} // namespace z3dmods::oot3d
