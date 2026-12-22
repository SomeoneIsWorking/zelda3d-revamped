// An outlined bitmap font of the game drawn again at a texture pack's scale: white glyphs in a dark
// edge with a drop shadow (OoT3D's message/sys8.qbf, the date and time on file select).
//
// The font's file stays as it is, so the game lays the text out as before; only its static glyph
// texture gets a larger image. Each glyph's white fill is drawn from an outline font stretched to
// the fill's box in the game's cell, and the edge and the shadow are made from it as the game's
// are: the edge one pixel out, the shadow the edged glyph one pixel lower. Their shades are the
// game's own, read from its cells.
#pragma once

#include "formats/qbf.hpp"

#include <filesystem>
#include <optional>
#include <vector>

namespace z3d::setup {

// Each of the font's cells, intensity and alpha, `scale` times larger; one whose glyph has no fill
// is clear.
[[nodiscard]] std::vector<Image> outlinedCells(const qbf::Font &font,
                                               const std::filesystem::path &outline,
                                               std::optional<int> weight, int scale);

} // namespace z3d::setup
