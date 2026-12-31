// The text font as one fixed texture: every text renderer keeps its font whole in the game's
// static glyph texture, so a texture pack can replace it (decomp docs/message.md).
#include "font_atlas.hpp"

#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's TextRenderer_Init, from hooks.s; `mode` is its glyph texture's.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): TextRenderer_Init's own arguments.
void textRendererGame(void *renderer, void *a1, void *a2, uint32_t a3, uint32_t mode, uint32_t a5,
                      uint32_t a6, uint32_t a7);
// The game's TextRenderer_AddGlyph, QbfFont_GetDefaultChar and QbfFont_FindGlyph, from hooks.s.
int32_t addGlyphGame(void *renderer, uint32_t character);
uint32_t defaultCharGame(const void *font);
int32_t findGlyphGame(const void *font, uint32_t character, void *glyph);

namespace {

// The character TextRenderer_AddGlyph is adding.
constinit uint32_t adding = 0;

// The static texture holds characters 0 to 255 by their codes; the control codes' cells take the
// font's characters past 255, in the table's order.
inline constexpr uint32_t kSpareCells = 0x20;

uint32_t glyphCode(const void *header, uint32_t index) {
  return guest::read<uint16_t>(header, kQbfHeaderSize + index * kQbfGlyphSize + kQbfGlyphCode);
}

// The glyph table's entry for `character`, a binary search as QbfFont_FindGlyph's; -1 for none.
int32_t glyphIndex(const void *header, uint32_t character) {
  int32_t low = 0;
  int32_t high = static_cast<int32_t>(guest::read<uint16_t>(header, kQbfGlyphCount)) - 1;
  while (low <= high) {
    const int32_t middle = (low + high) / 2;
    const uint32_t code = glyphCode(header, static_cast<uint32_t>(middle));
    if (code == character) {
      return middle;
    }
    if (character < code) {
      high = middle - 1;
    } else {
      low = middle + 1;
    }
  }
  return -1;
}

// The character in a cell of the static texture; 0 where the cell is free.
uint32_t cellCharacter(const void *font, uint32_t cell) {
  if (cell >= kSpareCells) {
    return cell;
  }
  const auto *header = guest::read<const void *>(font, kQbfFontData);
  if (header == nullptr) {
    return 0;
  }
  const uint32_t count = guest::read<uint16_t>(header, kQbfGlyphCount);
  uint32_t spare = 0;
  for (uint32_t i = 0; i < count; i++) {
    const uint32_t code = glyphCode(header, i);
    if (code >= kGlyphTextureChars) {
      if (spare == cell) {
        return code;
      }
      spare++;
    }
  }
  return 0;
}

// The cell a character is drawn from in the static texture.
uint32_t staticCell(const void *font, uint32_t character) {
  if (character < kGlyphTextureChars) {
    return character;
  }
  for (uint32_t cell = 0; cell < kSpareCells; cell++) {
    const uint32_t held = cellCharacter(font, cell);
    if (held == character) {
      return cell;
    }
    if (held == 0) {
      break;
    }
  }
  const auto *header = guest::read<const void *>(font, kQbfFontData);
  return header == nullptr ? 0 : guest::read<uint16_t>(header, kQbfDefaultChar);
}

} // namespace

// TextRenderer_Init, overridden: the game's, with the static glyph texture for every renderer.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): TextRenderer_Init's own arguments.
void initTextRenderer(void *renderer, void *a1, void *a2, uint32_t a3, uint32_t /*mode*/,
                      uint32_t a5, uint32_t a6, uint32_t a7) {
  textRendererGame(renderer, a1, a2, a3, kGlyphTextureStatic, a5, a6, a7);
}

FontGlyph fontGlyph(const void *font, uint32_t character) {
  const auto *header = guest::read<const void *>(font, kQbfFontData);
  if (header == nullptr) {
    return {};
  }
  int32_t index = glyphIndex(header, character);
  if (index < 0) {
    character = guest::read<uint16_t>(header, kQbfDefaultChar);
    index = glyphIndex(header, character);
  }
  if (index < 0) {
    return {};
  }
  const uint32_t entry = kQbfHeaderSize + static_cast<uint32_t>(index) * kQbfGlyphSize;
  return {staticCell(font, character), guest::read<uint8_t>(header, entry + kQbfGlyphLeft),
          guest::read<uint8_t>(header, entry + kQbfGlyphAdvance)};
}

// TextRenderer_AddGlyph, overridden: the game's, with the character it adds known to its lookups.
int32_t addGlyph(void *renderer, uint32_t character) {
  noteLetter(renderer, character);
  const uint32_t outer = adding;
  adding = character;
  const int32_t added = addGlyphGame(renderer, character);
  adding = outer;
  return added;
}

// QbfFont_GetDefaultChar, overridden: TextRenderer_AddGlyph's static branch asks it for the cell of
// a character past the texture's 256, which is the character's own spare cell where it has one.
uint32_t defaultChar(const void *font) {
  const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
  if (caller == kTextRendererAddGlyph + kAddGlyphStaticCellCall + 4) {
    return staticCell(font, adding);
  }
  return defaultCharGame(font);
}

// QbfFont_FindGlyph, overridden: TextRenderer_FillStaticGlyphTexture's lookup of each cell's glyph
// gets the character in that cell.
int32_t findGlyph(const void *font, uint32_t character, void *glyph) {
  const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
  if (caller == kTextRendererFillStatic + kFillStaticFindGlyphCall + 4) {
    return findGlyphGame(font, cellCharacter(font, character), glyph);
  }
  return findGlyphGame(font, character, glyph);
}

} // namespace z3dmods::oot3d
