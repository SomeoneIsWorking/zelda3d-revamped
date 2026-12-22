#include "imaging/outlined_font.hpp"

#include "imaging/channels.hpp"
#include "imaging/font.hpp"
#include "imaging/resize.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace z3d::setup {
namespace {

// A pixel of the game's cells is the glyph's fill from this intensity up, at full alpha, and its
// edge below the other.
constexpr int kFill = 0xAA;
constexpr int kEdge = 0x66;
// The size the outline font is first drawn at, before it is fitted to a fill.
constexpr int kTrial = 512;
constexpr int kTrialMiddle = kTrial / 2;

struct Shades {
  uint8_t edge = 0;
  uint8_t shadow = 0;
  uint8_t shadowAlpha = 0;
};

uint8_t lowMedian(std::vector<uint8_t> &values) {
  if (values.empty()) {
    throw std::runtime_error("an outlined font without an edge or a shadow");
  }
  const auto middle = values.begin() + static_cast<std::ptrdiff_t>((values.size() - 1) / 2);
  std::nth_element(values.begin(), middle, values.end());
  return *middle;
}

// As most of the game's pixels have them.
Shades shadesOf(const qbf::Font &font) {
  std::vector<uint8_t> edge;
  std::vector<uint8_t> shadow;
  std::vector<uint8_t> shadowAlpha;
  for (const Image &cell : font.cells) {
    for (size_t at = 0; at < cell.pixels.size(); at += 2) {
      const uint8_t intensity = cell.pixels[at];
      const uint8_t alpha = cell.pixels[at + 1];
      if (alpha == 255 && intensity < kEdge) {
        edge.push_back(intensity);
      } else if (alpha > 0 && alpha < 255) {
        shadow.push_back(intensity);
        shadowAlpha.push_back(alpha);
      }
    }
  }
  return {lowMedian(edge), lowMedian(shadow), lowMedian(shadowAlpha)};
}

std::optional<Box> fillBox(const Image &cell) {
  const auto full = [&cell](int index, int from) {
    return mapped(channel(cell, index), [from](int value) {
      return value >= from ? 255 : 0;
    });
  };
  return inkBox(multiply(full(0, kFill), full(1, 255)));
}

// `mask` grown by a disc of `radius` pixels.
Image dilated(const Image &mask, int radius) {
  Image out = mask;
  for (int dy = -radius; dy <= radius; ++dy) {
    for (int dx = -radius; dx <= radius; ++dx) {
      if ((dx != 0 || dy != 0) && dx * dx + dy * dy <= radius * radius) {
        out = lighter(out, offset(mask, dx, dy));
      }
    }
  }
  return out;
}

Image layer(uint8_t intensity, const Image &alpha) {
  return withAlpha(Image(alpha.size, 3, intensity), alpha);
}

} // namespace

std::vector<Image> outlinedCells(const qbf::Font &font, const std::filesystem::path &outline,
                                 std::optional<int> weight, int scale) {
  const Shades shades = shadesOf(font);
  const Font face(outline, kTrial, weight);
  std::map<size_t, char32_t> characterOf;
  for (const qbf::Glyph &glyph : font.glyphs) {
    characterOf.try_emplace(glyph.cell, glyph.code);
  }
  std::vector<Image> cells;
  for (size_t index = 0; index < font.cells.size(); ++index) {
    const auto box = fillBox(font.cells[index]);
    const auto character = characterOf.find(index);
    const Size large{font.cell.width * scale, font.cell.height * scale};
    if (!box || character == characterOf.end()) {
      cells.emplace_back(large, 2);
      continue;
    }
    Image trial({kTrial * 2, kTrial * 2}, 1);
    face.draw(trial, {kTrialMiddle, kTrialMiddle}, {&character->second, 1}, {255});
    const auto ink = inkBox(trial);
    if (!ink) {
      throw std::runtime_error("the outline font draws nothing for a glyph of the game's");
    }
    // Room for the edge and the shadow below it, so neither wraps around the cell.
    const int pad = 2 * scale;
    Image fill({large.width + 2 * pad, large.height + 2 * pad}, 1);
    paste(fill,
          resize(crop(trial, *ink), {box->size().width * scale, box->size().height * scale},
                 Filter::Lanczos),
          {box->left * scale + pad, box->top * scale + pad});
    const Image edged = dilated(fill, scale);
    Image cell = layer(shades.shadow, mapped(offset(edged, 0, scale), [&shades](int value) {
                         return value * shades.shadowAlpha / 255;
                       }));
    lay(cell, layer(shades.edge, edged));
    lay(cell, layer(255, fill));
    cell = crop(cell, {pad, pad, pad + large.width, pad + large.height});
    const Image intensity = channel(cell, 0);
    const Image alpha = alphaOf(cell);
    cells.push_back(merged({&intensity, &alpha}));
  }
  return cells;
}

} // namespace z3d::setup
