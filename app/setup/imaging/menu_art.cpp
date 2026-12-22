#include "imaging/menu_art.hpp"

#include "imaging/draw.hpp"
#include "imaging/resize.hpp"

#include <stdexcept>
#include <string>

namespace z3d::setup {
namespace {

// The panel and the cells in the game's slate blue, edged lighter.
constexpr Colour kSlate{18, 28, 37, 245};
constexpr Colour kSlateEdge{96, 120, 136, 255};
constexpr Colour kCell{30, 46, 58, 255};
constexpr Colour kCellEdge{78, 100, 116, 255};
constexpr Colour kCellLight{120, 146, 162, 110};
// Corner radii in the menu's pixels.
constexpr int kPanelRadius = 10;
constexpr int kCellRadius = 7;
// Each piece is drawn this many times larger and reduced, so its curves are smooth.
constexpr int kSupersample = 4;

Image rounded(Size size, Edges box, int radius, const Paint &paint) {
  Image layer(size, 4);
  drawRoundedRectangle(layer, box, radius, paint);
  return layer;
}

Image drawn(std::string_view name, Size size, int scale) {
  const double right = size.width;
  const double bottom = size.height;
  if (name == "panel") {
    return rounded(size, {0, 0, right - 1, bottom - 1}, kPanelRadius * scale,
                   {.fill = kSlate, .outline = kSlateEdge, .width = scale});
  }
  if (name != "cell") {
    throw std::runtime_error("no menu piece " + std::string(name));
  }
  const double edge = scale;
  Image cell = rounded(size, {edge, edge, right - edge, bottom - edge}, kCellRadius * scale,
                       {.fill = kCell, .outline = kCellEdge, .width = scale});
  // A lit inner edge along the top, as the game's stone catches the light.
  Image lit =
      rounded(size, {2 * edge, 2 * edge, right - 2 * edge, bottom - 2 * edge},
              (kCellRadius - 1) * scale, {.fill = {}, .outline = kCellLight, .width = scale});
  fill(lit, {0, size.height / 2, size.width, size.height}, {});
  lay(cell, lit);
  return cell;
}

} // namespace

Image menuPiece(std::string_view name, Size size, int scale) {
  return reduce(
      drawn(name, {size.width * kSupersample, size.height * kSupersample}, scale * kSupersample),
      kSupersample);
}

} // namespace z3d::setup
