#include "formats/qbf.hpp"

#include "formats/cells.hpp"

#include <algorithm>
#include <bit>
#include <map>
#include <stdexcept>

namespace z3d::setup::qbf {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'Q', 'B', 'F', '1'};
constexpr size_t kHeader = 0x10;
constexpr size_t kGlyph = 8;
static_assert(sizeof(Glyph) == kGlyph);
// The control codes' cells of the static glyph texture: they hold the characters past 255, in the
// table's order.
constexpr size_t kSpareCells = 0x20;

uint8_t level(uint8_t value) {
  return static_cast<uint8_t>((value + 8) / 17);
}

int rounded(int side) {
  return static_cast<int>(std::bit_ceil(static_cast<uint32_t>(side)));
}

} // namespace

Font Font::parse(View data) {
  Font font;
  font.bits = read<uint8_t>(data, 12);
  if (read<std::array<uint8_t, 4>>(data, 0) != kMagic || (font.bits != 4 && font.bits != 8)) {
    throw std::runtime_error("not a QBF1 font of 4 or 8 bits");
  }
  const auto glyphs = read<uint16_t>(data, 4);
  const auto cells = read<uint16_t>(data, 6);
  font.defaultChar = read<uint16_t>(data, 8);
  font.unknown = read<uint16_t>(data, 10);
  font.cell = {read<uint8_t>(data, 13), read<uint8_t>(data, 14)};
  font.format = read<uint8_t>(data, 15);
  for (size_t index = 0; index < glyphs; ++index) {
    font.glyphs.push_back(read<Glyph>(data, kHeader + index * kGlyph));
  }
  const auto texels = static_cast<size_t>(font.cell.width) * static_cast<size_t>(font.cell.height);
  const size_t size = texels * static_cast<size_t>(font.bits) / 8;
  const size_t base = kHeader + glyphs * kGlyph;
  if (data.size() != base + cells * size) {
    throw std::runtime_error("QBF1 font: the cells do not end at the file's end");
  }
  for (size_t index = 0; index < cells; ++index) {
    const View raw = slice(data, base + index * size, size);
    Image cell(font.cell, font.bits == 8 ? 2 : 1);
    // Either way a value is a nibble, the high one first.
    for (size_t value = 0; value < cell.pixels.size(); ++value) {
      const uint32_t shift = value % 2 == 0 ? 4 : 0;
      cell.pixels[value] = static_cast<uint8_t>(((uint32_t{raw[value / 2]} >> shift) & 15U) * 17U);
    }
    font.cells.push_back(std::move(cell));
  }
  return font;
}

Bytes Font::build() const {
  if (bits != 4) {
    throw std::runtime_error("only a 4-bit QBF1 font is written");
  }
  Bytes out;
  append(out, kMagic);
  append(out, std::array<uint16_t, 4>{static_cast<uint16_t>(glyphs.size()),
                                      static_cast<uint16_t>(cells.size()), defaultChar, unknown});
  append(out, std::array<uint8_t, 4>{4, static_cast<uint8_t>(cell.width),
                                     static_cast<uint8_t>(cell.height), format});
  for (const Glyph &glyph : glyphs) {
    append(out, glyph);
  }
  for (const Image &drawn : cells) {
    if (drawn.size != cell || drawn.channels != 1 || drawn.pixels.size() % 2 != 0) {
      throw std::runtime_error("QBF1 font: a cell of another size");
    }
    for (size_t texel = 0; texel < drawn.pixels.size(); texel += 2) {
      out.push_back(static_cast<uint8_t>((uint32_t{level(drawn.pixels[texel])} << 4U) |
                                         level(drawn.pixels[texel + 1])));
    }
  }
  return out;
}

Font Font::redrawn(const DrawnGlyphs &drawn) const {
  Font font = *this;
  for (Glyph &glyph : font.glyphs) {
    if (const auto found = drawn.find(glyph.code); found != drawn.end()) {
      font.cells.at(glyph.cell) = found->second.cell;
      glyph.left = static_cast<uint8_t>(found->second.left);
      glyph.advance = static_cast<uint8_t>(found->second.advance);
    }
  }
  return font;
}

std::array<std::optional<size_t>, kChars> Font::textureCells() const {
  std::map<size_t, size_t> byCode;
  std::vector<size_t> spare;
  for (const Glyph &glyph : glyphs) {
    byCode.insert_or_assign(glyph.code, glyph.cell);
    if (glyph.code >= kChars && spare.size() < kSpareCells) {
      spare.push_back(glyph.code);
    }
  }
  spare.resize(kSpareCells);
  std::array<std::optional<size_t>, kChars> out;
  for (size_t index = 0; index < out.size(); ++index) {
    auto found = byCode.find(index < kSpareCells ? spare[index] : index);
    if (found == byCode.end()) {
      found = byCode.find(defaultChar);
    }
    if (found != byCode.end() && found->second < cells.size()) {
      out[index] = found->second;
    }
  }
  return out;
}

Image staticTexture(const Font &font) {
  return staticTexture(font, font.cells);
}

Image staticTexture(const Font &font, const std::vector<Image> &cells) {
  const Image &first = cells.at(0);
  const int scale = first.size.width / font.cell.width;
  const Size pitch{rounded(font.cell.width) * scale, rounded(font.cell.height) * scale};
  Image texture({pitch.width * kColumns, pitch.height * (kChars / kColumns)}, first.channels);
  const auto places = font.textureCells();
  for (int index = 0; index < kChars; ++index) {
    if (const auto cell = places[static_cast<size_t>(index)]) {
      const Image &from = cells.at(*cell);
      layCell(texture, index % kColumns * pitch.width, index / kColumns * pitch.height, from,
              {0, 0, from.size.width, from.size.height});
    }
  }
  return texture;
}

} // namespace z3d::setup::qbf
