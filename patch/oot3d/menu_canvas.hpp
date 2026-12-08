// The single-screen menus' drawing (docs/plans/oot3d-single-screen.md): the shared menu atlas's
// pieces, the game's item icons, its font's glyphs and its message prompt icons, each kind a pool
// of layouts of the game's own (menu_layout.hpp) built with the pause screens and drawn in the
// touch screen's pass, which the One Screen shows on the top screen. Calls are in the top screen's
// pixels; what is drawn later goes over what is drawn earlier, a layout at a time, so a caller
// draws its pieces of one kind together.
#pragma once

#include "menu_atlas.hpp"
#include "menu_layout.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::oot3d {

enum class Align : uint8_t { Left, Centre, Right };

// The menus' text colours: dark ink, faded ink, the paper's own colour and gold.
enum class Ink : uint8_t { Dark, Faded, Paper, Gold };

class MenuCanvas {
public:
  // With the pause screens (pause_screens.cpp initItemMenu): the layouts made before are gone with
  // the screens' memory; the next ready makes them again.
  void forget() {
    built_ = false;
    wanted_ = true;
  }
  // Whether the canvas can draw: its layouts and sheets made on the first call after forget, once
  // the game's screens have made theirs. Only the single-screen design calls it, so the game's
  // screens alone keep their memory as before.
  bool ready();
  // Starts a frame of the menus at `alpha`.
  void begin(float alpha);
  // A piece with its top left at (x, y), at its own size or stretched to width x height.
  void piece(const AtlasPiece &piece, float x, float y);
  void piece(const AtlasPiece &piece, float x, float y, float width, float height);
  // The item's icon, `size` across, centred on (x, y); its count when `count` is set.
  void item(uint8_t item, float x, float y, float size, bool count);
  // Message `message` in the game's font, its cells `size` high: its first line's middle at y,
  // each line `size` below the last; its prompt icons ({24:xx}) inline. Its widest line's width.
  float text(int32_t message, float x, float y, Align align, float size, Ink ink);
  // The message's widest line's width at `size`, as text draws it.
  [[nodiscard]] float width(int32_t message, float size) const;
  // Draws the frame: every layout used, in the order used.
  void end();

private:
  enum class Kind : uint8_t { Atlas, Items, Glyphs, Icons };
  static constexpr size_t kKinds = 4;
  static constexpr size_t kLayouts = 15;
  struct Pool {
    Kind kind;
    uint32_t quads;
    size_t layouts;
  };
  static constexpr Pool kPools[kKinds] = {
      {Kind::Atlas, 48, 4}, {Kind::Items, 40, 2}, {Kind::Glyphs, 64, 8}, {Kind::Icons, 16, 1}};

  void build();
  // A quad from the kind's layout in use, or the kind's next free one; false when they are spent.
  bool take(Kind kind, size_t &layout, uint32_t &quad);
  // A glyph's or an icon's quad at (x, y), `size` square, from its sheet's cell at (u, v).
  void cell(Kind kind, float u, float v, float cellSide, float x, float y, float size, Ink ink);

  MenuLayout layouts_[kLayouts];
  Kind kinds_[kLayouts] = {};
  uint32_t counts_[kLayouts] = {};
  uint32_t used_[kLayouts] = {};
  bool taken_[kLayouts] = {};
  // The layouts in the order this frame took them.
  size_t order_[kLayouts] = {};
  size_t ordered_ = 0;
  float alpha_ = 1.0F;
  bool built_ = false;
  bool wanted_ = false;
};

// The message's text in the language the game reads (MessageManager.language), and its length; null
// for a number the file lacks.
const uint8_t *menuMessage(int32_t number, uint32_t &length);

} // namespace z3dmods::oot3d
