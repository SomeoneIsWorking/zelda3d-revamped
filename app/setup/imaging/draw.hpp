// Shapes drawn onto an image of any channels, with hard edges. A colour replaces what is there, its
// alpha too. Coordinates are pixels from the top left, a shape's right and bottom edges inside it.
#pragma once

#include "imaging/compose.hpp"

#include <optional>
#include <span>

namespace z3d::setup {

struct Point {
  double x = 0;
  double y = 0;
};

struct Edges {
  double left = 0;
  double top = 0;
  double right = 0;
  double bottom = 0;
};

// A shape's inside and its outline of `width` pixels, each drawn where it has a colour.
struct Paint {
  std::optional<Colour> fill;
  std::optional<Colour> outline;
  int width = 1;
};

void drawPolygon(Image &image, std::span<const Point> points, const Paint &paint);
void drawRectangle(Image &image, Edges box, const Paint &paint);
void drawRoundedRectangle(Image &image, Edges box, double radius, const Paint &paint);
void drawEllipse(Image &image, Edges box, const Paint &paint);
// Through every point in turn, its corners not joined.
void drawLine(Image &image, std::span<const Point> points, Colour colour, int width = 1);
// `colour` mixed in by `mask`, one channel.
void drawMask(Image &image, const Image &mask, Place at, Colour colour);

} // namespace z3d::setup
