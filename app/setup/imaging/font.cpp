#include "imaging/font.hpp"

#include "base/file.hpp"
#include "base/whole.hpp"
#include "imaging/arithmetic.hpp"
#include "imaging/kerning.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_ADVANCES_H
#include FT_GLYPH_H
#include FT_MULTIPLE_MASTERS_H
#include FT_STROKER_H
#include FT_TRUETYPE_TABLES_H

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

void check(FT_Error error, const char *what) {
  if (error != 0) {
    throw std::runtime_error(std::string(what) + ": FreeType's error " + std::to_string(error));
  }
}

// FreeType's 64ths of a pixel to whole ones.
int pixels(FT_Pos value) {
  return static_cast<int>(floorDiv(value + 32, 64));
}

// Whether the character only says how text breaks, joins or runs, and is not shown (Unicode's
// Default_Ignorable_Code_Point, as text layout takes it): the soft hyphen above all.
bool unseen(char32_t character) {
  constexpr std::array<std::pair<char32_t, char32_t>, 12> kRanges{{
      {0x00AD, 0x00AD},
      {0x034F, 0x034F},
      {0x061C, 0x061C},
      {0x17B4, 0x17B5},
      {0x180B, 0x180E},
      {0x200B, 0x200F},
      {0x202A, 0x202E},
      {0x2060, 0x206F},
      {0xFE00, 0xFE0F},
      {0xFEFF, 0xFEFF},
      {0xFFF0, 0xFFF8},
      {0xE0000, 0xE0FFF},
  }};
  return std::ranges::any_of(kRanges, [character](const auto &range) {
    return character >= range.first && character <= range.second;
  });
}

struct GlyphFreed {
  void operator()(FT_Glyph glyph) const {
    FT_Done_Glyph(glyph);
  }
};
using Glyph = std::unique_ptr<FT_GlyphRec_, GlyphFreed>;

Glyph loaded(FT_Face face, FT_UInt index, FT_Int32 flags) {
  check(FT_Load_Glyph(face, index, flags), "a glyph that does not load");
  FT_Glyph glyph = nullptr;
  check(FT_Get_Glyph(face->glyph, &glyph), "a glyph that does not copy");
  return Glyph(glyph);
}

// A glyph and how far the pen moves after it, in 64ths.
struct Placed {
  FT_UInt index = 0;
  FT_Pos advance = 0;
};

// The text's box in whole pixels: from the least of the pen's start and the ink's left, and the top
// above the baseline.
struct Extent {
  int left = 0;
  int right = 0;
  int bottom = 0;
  int top = 0;
  // The anchor from the pen's start on the baseline.
  int anchorX = 0;
  int anchorY = 0;
};

} // namespace

struct Font::Face {
  Bytes file;
  Bytes gpos;
  Kerning kerning;
  FT_Library library = nullptr;
  FT_Face face = nullptr;

  Face() = default;
  Face(const Face &) = delete;
  Face &operator=(const Face &) = delete;
  ~Face() {
    if (face != nullptr) {
      FT_Done_Face(face);
    }
    if (library != nullptr) {
      FT_Done_FreeType(library);
    }
  }

  // Glyphs keep their hinted shapes, but the pen moves as designed, so words are as wide at every
  // size.
  [[nodiscard]] std::vector<Placed> layout(std::u32string_view text) const {
    std::vector<Placed> out;
    // The kerning in 64ths as HarfBuzz scales it: by the em's own whole size, halves up.
    constexpr int64_t kOne = 0x10000;
    constexpr int64_t kHalf = kOne / 2;
    const int64_t em = face->units_per_EM;
    const int64_t size = floorDiv(face->size->metrics.x_scale * em + kHalf, kOne);
    const int64_t scale = size * kOne / em;
    for (const char32_t character : text) {
      if (unseen(character)) {
        continue;
      }
      const FT_UInt index = FT_Get_Char_Index(face, character);
      FT_Fixed advance = 0;
      check(FT_Get_Advance(face, index, FT_LOAD_NO_HINTING, &advance), "a glyph without a width");
      if (!out.empty()) {
        out.back().advance += static_cast<FT_Pos>(
            floorDiv(kerning.between(out.back().index, index) * scale + kHalf, kOne));
      }
      out.push_back({index, static_cast<FT_Pos>(floorDiv(advance + 512, 1024))});
    }
    return out;
  }

  [[nodiscard]] Extent extent(const std::vector<Placed> &glyphs, Anchor anchor,
                              FT_Int32 flags) const {
    Extent out;
    FT_Pos pen = 0;
    for (const auto &[index, advance] : glyphs) {
      const int x = pixels(pen);
      pen += advance;
      FT_BBox box;
      FT_Glyph_Get_CBox(loaded(face, index, flags).get(), FT_GLYPH_BBOX_PIXELS, &box);
      out.left = std::min(out.left, static_cast<int>(box.xMin) + x);
      out.right = std::max({out.right, pixels(pen), static_cast<int>(box.xMax) + x});
      out.bottom = std::min(out.bottom, static_cast<int>(box.yMin));
      out.top = std::max(out.top, static_cast<int>(box.yMax));
    }
    const FT_Size_Metrics &metrics = face->size->metrics;
    switch (anchor) {
    case Anchor::AscenderLeft:
      out.anchorY = pixels(metrics.ascender);
      break;
    case Anchor::BaselineLeft:
      break;
    case Anchor::Middle:
      out.anchorX = pixels(pen / 2);
      out.anchorY = pixels((metrics.ascender + metrics.descender) / 2);
      break;
    }
    return out;
  }

  void draw(Image &image, Point at, std::u32string_view text, Colour colour, Anchor anchor,
            int stroke) const;
};

void Font::Face::draw(Image &image, Point at, std::u32string_view text, Colour colour,
                      Anchor anchor, int stroke) const {
  const std::vector<Placed> glyphs = layout(text);
  if (glyphs.empty()) {
    return;
  }
  const FT_Int32 flags = stroke != 0 ? FT_LOAD_NO_BITMAP : FT_LOAD_DEFAULT;
  const Extent extent = this->extent(glyphs, anchor, flags);
  // The place's fraction moves the glyphs inside the mask, its whole part the mask.
  const auto fractionX = static_cast<float>(at.x - std::trunc(at.x));
  const auto fractionY = static_cast<float>(at.y - std::trunc(at.y));
  const auto room = static_cast<float>(stroke) * 2;
  Image mask({extent.right - extent.left + static_cast<int>(std::ceil(room + fractionX)),
              extent.top - extent.bottom + static_cast<int>(std::ceil(room + fractionY))},
             1);
  // The ink's own corner, which hinting may leave inside the box's.
  const auto drawing =
      static_cast<FT_Int32>(static_cast<uint32_t>(flags) | uint32_t{FT_LOAD_RENDER});
  FT_Pos pen = 0;
  int left = 0;
  int top = 0;
  for (const auto &[index, advance] : glyphs) {
    check(FT_Load_Glyph(face, index, drawing), "a glyph that does not draw");
    left = std::min(left, face->glyph->bitmap_left + pixels(pen));
    top = std::max(top, face->glyph->bitmap_top);
    pen += advance;
  }
  pen = std::lround((static_cast<float>(stroke - left) + fractionX) * 64);
  const int baseline = pixels(std::lround((static_cast<float>(-top - stroke) - fractionY) * 64));

  const std::unique_ptr<FT_StrokerRec_, decltype(&FT_Stroker_Done)> stroker(
      [&] {
        FT_Stroker made = nullptr;
        if (stroke != 0) {
          check(FT_Stroker_New(library, &made), "no stroker");
          FT_Stroker_Set(made, FT_Fixed{stroke} * 64, FT_STROKER_LINECAP_ROUND,
                         FT_STROKER_LINEJOIN_ROUND, 0);
        }
        return made;
      }(),
      FT_Stroker_Done);
  for (const auto &[index, advance] : glyphs) {
    FT_Glyph glyph = loaded(face, index, flags).release();
    if (stroker != nullptr) {
      check(FT_Glyph_StrokeBorder(&glyph, stroker.get(), 0, 1), "a glyph without an outline");
    }
    if (const FT_Error error = FT_Glyph_To_Bitmap(&glyph, FT_RENDER_MODE_NORMAL, nullptr, 1)) {
      FT_Done_Glyph(glyph);
      check(error, "a glyph that does not draw");
    }
    const Glyph drawn(glyph);
    const auto *bitmap = reinterpret_cast<const FT_BitmapGlyphRec_ *>(glyph);
    const int x = pixels(pen) + bitmap->left;
    const int y = -(baseline + bitmap->top);
    for (int row = 0; row < static_cast<int>(bitmap->bitmap.rows); ++row) {
      const uint8_t *from =
          bitmap->bitmap.buffer + static_cast<ptrdiff_t>(row) * bitmap->bitmap.pitch;
      for (int column = 0; column < static_cast<int>(bitmap->bitmap.width); ++column) {
        const int toX = x + column;
        const int toY = y + row;
        if (from[column] == 0 || toX < 0 || toY < 0 || toX >= mask.size.width ||
            toY >= mask.size.height) {
          continue;
        }
        uint8_t &to = *mask.at(toX, toY);
        to = static_cast<uint8_t>(std::min(from[column] + times255(to, 255U - from[column]), 255));
      }
    }
    pen += advance;
  }
  drawMask(image, mask,
           {static_cast<int>(at.x) + extent.left - extent.anchorX - stroke,
            static_cast<int>(at.y) + extent.anchorY - extent.top - stroke},
           colour);
}

std::u32string characters(std::string_view utf8) {
  std::u32string out;
  for (size_t at = 0; at < utf8.size();) {
    const auto lead = static_cast<uint8_t>(utf8[at++]);
    const int more = lead < 0x80   ? 0
                     : lead < 0xC2 ? -1
                     : lead < 0xE0 ? 1
                     : lead < 0xF0 ? 2
                     : lead < 0xF5 ? 3
                                   : -1;
    char32_t character = more <= 0 ? lead : lead & (0x3FU >> static_cast<uint32_t>(more));
    for (int left = more; left > 0; --left) {
      const auto next = at < utf8.size() ? static_cast<uint8_t>(utf8[at++]) : uint8_t{0};
      if ((next & 0xC0U) != 0x80U) {
        throw std::invalid_argument("text that is not UTF-8");
      }
      character = (character << 6U) | (next & 0x3FU);
    }
    if (more < 0) {
      throw std::invalid_argument("text that is not UTF-8");
    }
    out.push_back(character);
  }
  return out;
}

Font::Font(const std::filesystem::path &file, double size, std::optional<int> weight)
    : face_(std::make_unique<Face>()) {
  Face &made = *face_;
  made.file = readFile(file);
  check(FT_Init_FreeType(&made.library), "no FreeType");
  check(FT_New_Memory_Face(made.library, made.file.data(), static_cast<FT_Long>(made.file.size()),
                           0, &made.face),
        "a font that does not read");
  const auto side = static_cast<FT_Long>(static_cast<float>(size) * 64);
  FT_Size_RequestRec request{FT_SIZE_REQUEST_TYPE_NOMINAL, side, side, 0, 0};
  check(FT_Request_Size(made.face, &request), "a font without that size");
  if (weight) {
    FT_Fixed axis = FT_Fixed{*weight} * 65536;
    check(FT_Set_Var_Design_Coordinates(made.face, 1, &axis), "a font without weights");
  }
  FT_ULong length = 0;
  constexpr FT_ULong kGpos = FT_MAKE_TAG('G', 'P', 'O', 'S');
  if (FT_Load_Sfnt_Table(made.face, kGpos, 0, nullptr, &length) == 0) {
    made.gpos.resize(length);
    check(FT_Load_Sfnt_Table(made.face, kGpos, 0, made.gpos.data(), &length),
          "a font's kerning cut short");
  }
  made.kerning = Kerning(View(made.gpos));
}

Font::~Font() = default;
Font::Font(Font &&) noexcept = default;
Font &Font::operator=(Font &&) noexcept = default;

bool Font::has(char32_t character) const {
  return FT_Get_Char_Index(face_->face, character) != 0;
}

Edges Font::inkOf(std::u32string_view text, Anchor anchor, double stroke) const {
  const Extent extent = face_->extent(face_->layout(text), anchor, FT_LOAD_DEFAULT);
  return {extent.left - extent.anchorX - stroke, extent.anchorY - extent.top - stroke,
          extent.right - extent.anchorX + stroke, extent.anchorY - extent.bottom + stroke};
}

double Font::lengthOf(std::u32string_view text) const {
  FT_Pos sum = 0;
  for (const Placed &glyph : face_->layout(text)) {
    sum += glyph.advance;
  }
  return static_cast<double>(sum) / 64;
}

void Font::draw(Image &image, Point at, std::u32string_view text, Colour colour,
                Anchor anchor) const {
  face_->draw(image, at, text, colour, anchor, 0);
}

void Font::drawOutlined(Image &image, Point at, std::u32string_view text, Colour colour, int stroke,
                        Colour outline) const {
  if (stroke != 0) {
    face_->draw(image, at, text, outline, Anchor::AscenderLeft, stroke);
  }
  face_->draw(image, at, text, colour, Anchor::AscenderLeft, 0);
}

} // namespace z3d::setup
