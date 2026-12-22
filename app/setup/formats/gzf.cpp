#include "formats/gzf.hpp"

#include "formats/cells.hpp"
#include "formats/pica_texture.hpp"

#include <algorithm>
#include <stdexcept>

namespace z3d::setup::gzf {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'G', 'Z', 'F', 'X'};
constexpr size_t kSheetTable = 0x08;
constexpr size_t kSheetCount = 0x10;
constexpr size_t kGlyphCount = 0x14;
constexpr size_t kCellWidth = 0x22;
constexpr size_t kCellHeight = 0x28;
constexpr size_t kGlyph = 12;
static_assert(sizeof(Glyph) == kGlyph);

struct Sheet {
  uint32_t offset;
  uint16_t width;
  uint16_t height;
};
static_assert(sizeof(Sheet) == 8);

Sheet sheetAt(View data, size_t index) {
  return read<Sheet>(data, read<uint16_t>(data, kSheetTable) + index * sizeof(Sheet));
}

size_t glyphAt(View data, size_t sheets, size_t index) {
  return read<uint16_t>(data, kSheetTable) + sheets * sizeof(Sheet) + index * kGlyph;
}

} // namespace

Font Font::parse(View data) {
  if (read<std::array<uint8_t, 4>>(data, 0) != kMagic) {
    throw std::runtime_error("not a GZFX font");
  }
  const auto sheetCount = read<uint32_t>(data, kSheetCount);
  const auto glyphCount = read<uint32_t>(data, kGlyphCount);
  Font font;
  size_t first = data.size();
  for (size_t index = 0; index < sheetCount; ++index) {
    const auto [offset, width, height] = sheetAt(data, index);
    first = std::min<size_t>(first, offset);
    const Size size{width, height};
    const Image shown =
        pica::decode(slice(data, offset, pica::levelSize(size, pica::kA4)), size, pica::kA4);
    Image alpha(size, 1);
    for (size_t texel = 0; texel < alpha.pixels.size(); ++texel) {
      alpha.pixels[texel] = shown.pixels[texel * 4 + 3];
    }
    font.sheets.push_back(std::move(alpha));
  }
  for (size_t index = 0; index < glyphCount; ++index) {
    font.glyphs.push_back(read<Glyph>(data, glyphAt(data, sheetCount, index)));
  }
  const View head = slice(data, 0, first);
  font.head.assign(head.begin(), head.end());
  font.cellSize = {read<uint16_t>(data, kCellWidth),
                   static_cast<int>(read<uint32_t>(data, kCellHeight))};
  return font;
}

std::vector<Bytes> Font::sheetBytes() const {
  std::vector<Bytes> out;
  out.reserve(sheets.size());
  for (const Image &sheet : sheets) {
    out.push_back(pica::encodeA4(sheet));
  }
  return out;
}

Bytes Font::build() const {
  Bytes out = head;
  for (size_t index = 0; index < glyphs.size(); ++index) {
    write(out, glyphAt(head, sheets.size(), index), glyphs[index]);
  }
  size_t index = 0;
  for (const Bytes &sheet : sheetBytes()) {
    if (sheetAt(head, index++).offset != out.size()) {
      throw std::runtime_error("GZFX font: the sheets do not follow one another");
    }
    out.insert(out.end(), sheet.begin(), sheet.end());
  }
  return out;
}

Box Font::box(const Glyph &glyph, int scale) const {
  const Size cell{cellSize.width * scale, cellSize.height * scale};
  const int left = glyph.column * cell.width;
  const int top = glyph.row * cell.height;
  return {left, top, left + cell.width, top + cell.height};
}

Image Font::cell(const Glyph &glyph) const {
  Image out(cellSize, 1);
  layCell(out, 0, 0, sheets.at(glyph.sheet), box(glyph));
  return out;
}

Font Font::redrawn(const DrawnGlyphs &drawn) const {
  Font font = *this;
  for (Glyph &glyph : font.glyphs) {
    if (const auto found = drawn.find(glyph.code); found != drawn.end()) {
      const auto &[left, advance, cell] = found->second;
      const Box to = box(glyph);
      layCell(font.sheets.at(glyph.sheet), to.left, to.top, cell,
              {0, 0, cell.size.width, cell.size.height});
      glyph.left = static_cast<uint16_t>(left);
      glyph.advance = static_cast<uint16_t>(advance);
    }
  }
  return font;
}

} // namespace z3d::setup::gzf
