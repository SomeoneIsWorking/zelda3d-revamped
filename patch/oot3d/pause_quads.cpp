#include "pause_quads.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

// Each tab's face and three frames.
inline constexpr uint32_t kTabFrames = 3;
// The tabs moved right of the game's places, leaving room between BACK and the Gear tab for the
// screen's prompts; the Items tab still ends left of the item screen's slot column.
inline constexpr float kTabsShift = 24.0F;

} // namespace

Box PauseQuads::tableQuad(const PauseLayout &layout, uint32_t quad) {
  const auto *at = reinterpret_cast<const float *>(layout.tables.positions);
  const auto *size = reinterpret_cast<const float *>(layout.tables.sizes);
  return {at[2 * quad], at[2 * quad + 1], size[2 * quad], size[2 * quad + 1]};
}

void PauseQuads::build(uintptr_t batch, const PauseLayout &layout, bool hidden) {
  layout_ = layout;
  hidden_ = hidden;
  corner_ = backShift();
  constexpr Shift kOff{kOffScreen, 0.0F};
  const Shift back = hidden ? kOff : corner_;
  // Their open sides stay on the picture's foot.
  const Shift tabs = hidden ? kOff : Shift{kTabsShift, corner_.y};
  shiftQuads(batch, layout.tables, {layout.back, kBackQuads}, back);
  shiftQuads(batch, layout.tables, {layout.backLit, layout.backLitQuads}, back);
  shiftQuads(batch, layout.tables, {layout.bar, kBarQuads}, kOff);
  shiftQuads(batch, layout.tables, {layout.faces, kTabs}, tabs);
  shiftQuads(batch, layout.tables, {layout.frames, kTabs * kTabFrames}, tabs);
  for (uint32_t index = 0; index < kTabs; ++index) {
    Box face = tableQuad(layout, layout.faces + index);
    face.x += tabs.x;
    face.y += tabs.y;
    tabs_[index] = face;
  }
}

void PauseQuads::follow(uintptr_t batch) {
  if (!hidden_ && !(corner_ == backShift())) {
    build(batch, layout_);
  }
}

// The game hit-tests a tab with its face's place across and its size.
bool PauseQuads::tab(const Rect &asked, Box &drawn) const {
  for (uint32_t index = 0; index < kTabs; ++index) {
    const Box face = tableQuad(layout_, layout_.faces + index);
    if (static_cast<int32_t>(face.x) == asked.x &&
        static_cast<int32_t>(face.width) == asked.width &&
        static_cast<int32_t>(face.height) == asked.height) {
      drawn = tabs_[index];
      return true;
    }
  }
  return false;
}

Box PauseQuads::back() const {
  const Box back = tableQuad(layout_, layout_.back);
  const Box end = tableQuad(layout_, layout_.back + 1);
  return {back.x + corner_.x, back.y + corner_.y, end.x + end.width - back.x, back.height};
}

} // namespace z3dmods::oot3d
