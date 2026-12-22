#include "vegetation/ivy_art.hpp"

#include "base/python_random.hpp"
#include "formats/etc1.hpp"
#include "formats/pica_texture.hpp"
#include "imaging/channels.hpp"
#include "imaging/draw.hpp"
#include "imaging/filters.hpp"
#include "imaging/png.hpp"
#include "imaging/resize.hpp"
#include "vegetation/cards.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <ranges>
#include <vector>

namespace z3d::setup::vegetation {
namespace {

// A leaf with its stalk at the top's middle and its tip at the bottom, in the image's left
// kLeafShare; a stem's bark down the strip from kStemLeft to kStemRight of the width.
constexpr double kLeafShare = 0.75;
constexpr double kStemLeft = 0.8;
constexpr double kStemRight = 0.95;
// One side of the leaf's outline from its stalk to its tip, across and along, both of its length.
constexpr std::array<Point, 14> kOutline{{{0.0, 0.08},
                                          {0.06, 0.03},
                                          {0.14, 0.015},
                                          {0.23, 0.04},
                                          {0.31, 0.11},
                                          {0.355, 0.21},
                                          {0.37, 0.33},
                                          {0.36, 0.45},
                                          {0.32, 0.58},
                                          {0.26, 0.7},
                                          {0.18, 0.81},
                                          {0.09, 0.9},
                                          {0.03, 0.96},
                                          {0.0, 1.0}}};
// A side vein: where it leaves the midrib, and where it ends.
struct Vein {
  double start;
  double across;
  double along;
};
constexpr std::array<Vein, 5> kVeins{{{0.14, 0.27, 0.24},
                                      {0.26, 0.31, 0.42},
                                      {0.4, 0.29, 0.58},
                                      {0.55, 0.22, 0.72},
                                      {0.7, 0.13, 0.85}}};
constexpr Colour kLeafDark{36, 60, 24};
constexpr Colour kLeafLight{70, 96, 40};
constexpr Colour kVein{104, 124, 68};
constexpr Colour kRim{32, 58, 18};
constexpr Colour kStem{92, 74, 44};
constexpr Colour kStemLight{128, 108, 66};
// It is drawn this many times larger and made smaller.
constexpr int kFiner = 4;

// The marker's texture in the guest, and the pack's copy of it.
constexpr Size kGuestSize{128, 128};
constexpr int kPackSide = 512;

using Points = std::vector<Point>;

// Chaikin's corner cutting, the ends kept.
Points smoothed(Points points, int rounds) {
  for (int round = 0; round < rounds; ++round) {
    Points out{points.front()};
    for (size_t at = 0; at + 1 < points.size(); ++at) {
      const Point &a = points[at];
      const Point &b = points[at + 1];
      out.push_back({0.75 * a.x + 0.25 * b.x, 0.75 * a.y + 0.25 * b.y});
      out.push_back({0.25 * a.x + 0.75 * b.x, 0.25 * a.y + 0.75 * b.y});
    }
    out.push_back(points.back());
    points = std::move(out);
  }
  return points;
}

// The leaf's outline on an image `side` wide, down one side and up the other.
Points leafOutline(int side) {
  const double middle = side * kLeafShare / 2;
  const Points half = smoothed({kOutline.begin(), kOutline.end()}, 3);
  Points out;
  for (const Point &point : half) {
    out.push_back({middle + point.x * side, point.y * side});
  }
  for (const Point &point : half | std::views::reverse) {
    out.push_back({middle - point.x * side, point.y * side});
  }
  return out;
}

Paint inked(double value) {
  return {.fill = Colour{static_cast<uint8_t>(value)}, .outline = std::nullopt};
}

// `colour` over `image` by `mask`.
Image tinted(const Image &image, Colour colour, const Image &mask) {
  return composite(filled(image.size, 3, colour), image, mask);
}

// Darker at the stalk and the rim, lighter toward the middle of each half.
Image leafShade(const Points &outline, int side) {
  constexpr int kRings = 24;
  const double middle = side * kLeafShare / 2;
  Image out({side, side}, 1);
  for (int ring = kRings; ring > 0; --ring) {
    const double grown = static_cast<double>(ring) / kRings;
    Points shrunk;
    for (const Point &point : outline) {
      shrunk.push_back(
          {middle + (point.x - middle) * grown, side * (0.45 + (point.y / side - 0.45) * grown)});
    }
    drawPolygon(out, shrunk, inked(roundEven(255 * std::pow(1 - grown, 0.6))));
  }
  return gaussianBlur(out, static_cast<float>(side / 40.0));
}

Image mottling(int side) {
  PythonRandom pick(7U);
  const int coarse = side / kFiner / 4;
  Image noise({coarse, coarse}, 1);
  for (uint8_t &value : noise.pixels) {
    value = static_cast<uint8_t>(pick.below(256));
  }
  noise =
      gaussianBlur(resize(noise, {side, side}, Filter::Bicubic), static_cast<float>(side / 64.0));
  return toRgb(mapped(std::move(noise), [](int value) {
    return 150 + value * 2 / 5;
  }));
}

// The width of a leaf's lines, in an image of `side`.
int lineOf(int side) {
  return std::max(2, side / 90);
}

Image veins(int side) {
  const int width = lineOf(side);
  const double middle = side * kLeafShare / 2;
  Image out({side, side}, 1);
  const Points midrib{{middle, side * 0.07}, {middle, side * 0.96}};
  drawLine(out, midrib, {255}, width * 2);
  for (const Vein &vein : kVeins) {
    for (const int way : {-1, 1}) {
      const Points bent{
          {middle, vein.start * side},
          {middle + way * vein.across * 0.55 * side,
           (vein.start + vein.along) / 2 * side + 0.02 * side},
          {middle + way * vein.across * side, vein.along * side},
      };
      drawLine(out, smoothed(bent, 2), {200}, width);
    }
  }
  return mapped(gaussianBlur(out, static_cast<float>(width * 0.6)), [](int value) {
    return value * 9 / 20;
  });
}

// The stem's bark, lighter along its middle.
Image bark(Size size) {
  Image light(size, 1);
  for (int x = 0; x < size.width; ++x) {
    const double across = std::sin(std::numbers::pi * (x + 0.5) / size.width);
    const double value = roundEven(255 * std::pow(across, 0.7));
    for (int y = 0; y < size.height; ++y) {
      *light.at(x, y) = static_cast<uint8_t>(value);
    }
  }
  return tinted(filled(size, 3, kStem), kStemLight, light);
}

Image ivyTexture(int size) {
  const int side = size * kFiner;
  const Points outline = leafOutline(side);
  Image shape({side, side}, 1);
  drawPolygon(shape, outline, inked(255));

  Image color = tinted(filled(shape.size, 3, kLeafDark), kLeafLight, leafShade(outline, side));
  color = blend(color, multiply(color, mottling(side)), 0.6);
  const int line = lineOf(side);
  color = tinted(color, kVein, veins(side));
  const Image rim = subtract(shape, minFilter(shape, line * 2 + 1));
  color = tinted(color, kRim, gaussianBlur(rim, static_cast<float>(line)));

  Image out = withAlpha(color, shape);
  const int left = static_cast<int>(roundEven(kStemLeft * side));
  const int right = static_cast<int>(roundEven(kStemRight * side));
  paste(out, toRgba(bark({right - left, side})), {left, 0});
  return resize(out, {size, size}, Filter::Lanczos);
}

Bytes guestTexture() {
  return etc1::encode(ivyTexture(kGuestSize.width), true);
}

struct Grid {
  uint32_t rows = 0;
  uint32_t columns = 0;
};

// Vertices laid in rows from `first` on, as two triangles between each four.
void appendGrid(cmb::Indices &out, uint32_t first, Grid grid) {
  const auto [rows, columns] = grid;
  for (uint32_t row = 0; row + 1 < rows; ++row) {
    for (uint32_t column = 0; column + 1 < columns; ++column) {
      const uint32_t a = first + row * columns + column;
      const uint32_t b = a + columns;
      out.insert(out.end(), {a, b, b + 1, a, b + 1, a + 1});
    }
  }
}

} // namespace

Bytes ivyMarker(const cmb::Model &model, size_t mesh) {
  constexpr std::array kLeafRows{0.0, 0.45, 1.0};
  constexpr std::array kLeafColumns{-0.5, 0.0, 0.5};
  constexpr std::array kStemRows{0.0, 1.0};
  constexpr std::array kStemColumns{-0.5, 0.5};
  const cmb::Mesh &card = model.meshes.at(mesh);
  cmb::Part part;
  part.mesh = mesh;
  part.material = model.materialEntry(card.material);
  part.material[cmb::kMaterialCull] = cmb::kCullNone;
  part.vertices = cmb::columnsFor(cardSlices(model, model.shapes.at(card.shape)));

  // `at` is across, up and the piece, which tells the renderer what the vertex is of: 0 the leaf, 1
  // a strip of stem across the wall, 2 one out of it.
  const auto vertex = [&](const Vec3 &at, double u) {
    for (auto &[slice, column] : part.vertices) {
      switch (slice) {
      case cmb::Slice::Position:
        column.push(at);
        break;
      case cmb::Slice::Normal:
        column.push({0.0, 0.0, 1.0});
        break;
      case cmb::Slice::Color:
        column.push({1.0, 1.0, 1.0, 1.0});
        break;
      default:
        column.push({u, 1.0 - at[1]});
      }
    }
  };
  for (const double y : kLeafRows) {
    for (const double x : kLeafColumns) {
      vertex({x, y, 0.0}, (x + 0.5) * kLeafShare);
    }
  }
  appendGrid(part.indices, 0, {kLeafRows.size(), kLeafColumns.size()});
  uint32_t first = kLeafRows.size() * kLeafColumns.size();
  for (const double piece : {1.0, 2.0}) {
    for (const double y : kStemRows) {
      for (const double x : kStemColumns) {
        vertex({x, y, piece}, kStemLeft + (x + 0.5) * (kStemRight - kStemLeft));
      }
    }
    appendGrid(part.indices, first, {kStemRows.size(), kStemColumns.size()});
    first += kStemRows.size() * kStemColumns.size();
  }
  return cmb::Model::parse(model.alone({part})).withImage(0, kGuestSize, 1, guestTexture());
}

Files ivyPackImages(bool newHash) {
  const Bytes guest = guestTexture();
  const Image image = pica::decode(guest, kGuestSize, pica::kEtc1A4);
  return {{pica::packName(image, guest, pica::kEtc1A4, newHash), writePng(ivyTexture(kPackSide))}};
}

} // namespace z3d::setup::vegetation
