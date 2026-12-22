// A game's text font drawn again from an outline font: each glyph of the game's bitmap font in its
// cell at the game's size and at a texture pack's scale.
//
// The outline font is fitted to the bitmap font it replaces: its capitals as tall and on the same
// baseline, and tracked until a few lines of prose are as long. The game places glyphs on whole
// pixels, so each glyph is stretched across to a whole advance; lines keep an even rhythm at any
// scale.
#pragma once

#include "formats/drawn_glyph.hpp"
#include "imaging/font.hpp"

#include <filesystem>
#include <optional>

namespace z3d::setup {

class FittedFont {
public:
  struct Glyph {
    // At the game's size, in the sixteen levels its fonts hold.
    DrawnGlyph drawn;
    // The same cell at the scale.
    Image large;
  };

  // `cells` are the bitmap font's glyphs.
  FittedFont(const std::filesystem::path &outline, std::optional<int> weight,
             const DrawnGlyphs &cells, int scale);

  // None where the outline font lacks the character.
  [[nodiscard]] std::optional<Glyph> draw(char32_t character) const;

private:
  Size cell_;
  int scale_;
  int baseline_ = 0;
  Font font_;
  double tracking_ = 0;
};

} // namespace z3d::setup
