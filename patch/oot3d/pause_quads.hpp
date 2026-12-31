// A pause screen layout's quads our way, once the game builds them (decomp docs/pause.md): BACK in
// the view's corner, the tabs' bar off the screen and the tabs (Gear, Map, Items) along the
// bottom as the game lays them, their open sides on the screen's edge, moved right where the
// screen's prompts need more room beside BACK (pause_menu.cpp drawScreenPrompts); and where it
// draws BACK and the tabs for its hit tests.
#pragma once

#include "menu_quads.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// A rect in the touch screen's pixels.
struct Rect {
  int32_t x;
  int32_t y;
  int32_t width;
  int32_t height;
};

// A screen layout's tables and where its tabs, their bar and BACK are in them.
struct PauseLayout {
  QuadTables tables;
  // Gear's, Map's and Items' faces from here, and their frames, three each, from `frames`.
  uint32_t faces;
  uint32_t frames;
  // The tabs' bar's three quads from here.
  uint32_t bar;
  // BACK's two quads from here, and lit, `backLitQuads` of them from `backLit`.
  uint32_t back;
  uint32_t backLit;
  uint32_t backLitQuads;
};

// A place and size in the touch screen's pixels.
struct Box {
  float x;
  float y;
  float width;
  float height;
};

class PauseQuads {
public:
  // Places the quads of `batch`, built from `layout`'s tables, our way; where `hidden`, its tabs
  // and BACK off the screen (the single-screen menus' Map tab: the header's tabs and B do theirs).
  void build(uintptr_t batch, const PauseLayout &layout, bool hidden = false);
  // Before the screen is drawn: the quads placed again where the view's shape or the device in
  // use has changed.
  void follow(uintptr_t batch);
  // Whether `asked`, a hit test's rect, is a tab's where the game drew it, and then where we draw
  // that tab, in `drawn`.
  [[nodiscard]] bool tab(const Rect &asked, Box &drawn) const;
  // Where we draw BACK.
  [[nodiscard]] Box back() const;
  // Where we draw tab `index`'s face: Gear, Map, Items.
  [[nodiscard]] Box face(uint32_t index) const {
    return tabs_[index];
  }

  static constexpr uint32_t kTabs = 3;

private:
  static constexpr uint32_t kBarQuads = 3;
  static constexpr uint32_t kBackQuads = 2;

  [[nodiscard]] static Box tableQuad(const PauseLayout &layout, uint32_t quad);

  PauseLayout layout_{};
  bool hidden_ = false;
  // Where BACK was moved.
  Shift corner_;
  // How far right the tabs were.
  float across_ = 0.0F;
  Box tabs_[kTabs] = {};
};

} // namespace z3dmods::oot3d
