// The single-screen menus' canvas: layouts of the game's own kind in four pools, the menu atlas's
// pieces (tools/z3dmods/menu_atlas.py, shared with MM3D's menus), the game's item icons, the
// glyphs of the game's text font from a white copy of its static glyph texture
// (app/setup/imaging/text.hpp, menu_sheet) and the button prompts from our own sheet (prompts.hpp).
// The text is the game's message file's (patch/oot3d/menu_text.toml adds ours), laid out with the
// font's own advances (font_atlas.hpp). Decomp docs/pause.md and docs/message.md.
#include "menu_canvas.hpp"

#include "../common/guest.hpp"
#include "font_atlas.hpp"
#include "game.hpp"
#include "prompts.hpp"
#include "romfs_file.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

using SetIconFn = void (*)(void *layout, int32_t node, int32_t item);
// An item's picture in the game's sheet of them (decomp docs/hud.md "Item icons").
inline constexpr uint32_t kItemColumns = 12;
inline constexpr uint32_t kItemCell = 42;
using QmFindFn = const uint8_t *(*)(const void *file, uint32_t number);
using QmAtFn = const uint8_t *(*)(const void *file, uint32_t offset);

// The white copy of the static glyph texture (app/setup/imaging/text.hpp's menu_sheet): sixteen
// cells a row.
inline constexpr char kFontSheet[] = "rom:/menu/z3d_font.ctxb";
inline constexpr float kFontSheetSide = 256.0F;
inline constexpr float kGlyphCell = 16.0F;
inline constexpr uint32_t kGlyphColumns = 16;
// A message's codes: a prefix, the code, its argument bytes (app/setup/formats/qm.hpp, from the
// game's table at 0x4D6708); a line break, the end and a prompt icon.
inline constexpr uint8_t kPrefix = 0x7F;
inline constexpr uint8_t kCodeEnd = 0x00;
inline constexpr uint8_t kCodeNewLine = 0x1C;
inline constexpr uint8_t kCodeIcon = 0x24;
inline constexpr uint8_t kArgumentBytes[0x27] = {0, 0, 1, 2, 0, 0, 1, 0, 1, 0, 1, 0, 0,
                                                 5, 5, 1, 1, 3, 0, 0, 0, 0, 0, 0, 1, 0,
                                                 4, 6, 0, 1, 0, 0, 0, 0, 0, 1, 1, 3, 1};
inline constexpr uint8_t kSpace = 0x20;
// Past the screen's right edge.
inline constexpr float kOffScreen = 1000.0F;
// The inks' colours, as the menu atlas's (menu_atlas.py INK, DIM, PAPER and GOLD).
struct Rgb {
  float red;
  float green;
  float blue;
};
inline constexpr Rgb kInks[] = {{58.0F / 255.0F, 40.0F / 255.0F, 28.0F / 255.0F},
                                {150.0F / 255.0F, 130.0F / 255.0F, 105.0F / 255.0F},
                                {236.0F / 255.0F, 224.0F / 255.0F, 196.0F / 255.0F},
                                {214.0F / 255.0F, 170.0F / 255.0F, 70.0F / 255.0F},
                                {1.0F, 1.0F, 1.0F},
                                {0.08F, 0.08F, 0.08F}};
inline constexpr Rgb kWhite = {1.0F, 1.0F, 1.0F};

void *messageFont() {
  return reinterpret_cast<void *>(kMessageManager + kMessageManagerFont);
}

// A message's text as characters and icons, a line at a time.
class TextWalk {
public:
  TextWalk(const uint8_t *text, uint32_t length) : at_(text), end_(text + length) {
  }

  enum class Step : uint8_t { Character, Icon, NewLine, End };

  // The next character (its code point) or icon (its code), or a line's or the text's end.
  Step next(uint32_t &value) {
    while (at_ < end_) {
      const uint8_t byte = *at_++;
      if (byte == kPrefix) {
        if (at_ >= end_) {
          return Step::End;
        }
        const uint8_t code = *at_++;
        const uint8_t *arguments = at_;
        at_ += code < sizeof(kArgumentBytes) ? kArgumentBytes[code] : 0;
        if (code == kCodeEnd) {
          return Step::End;
        }
        if (code == kCodeNewLine) {
          return Step::NewLine;
        }
        if (code == kCodeIcon && arguments < end_) {
          value = *arguments;
          return Step::Icon;
        }
        continue;
      }
      if (byte == 0) {
        return Step::End;
      }
      value = decode(byte);
      return Step::Character;
    }
    return Step::End;
  }

private:
  // UTF-8: the lead byte's bits, then six from each continuation byte.
  uint32_t decode(uint8_t lead) {
    uint32_t extra = 0;
    uint32_t value = lead;
    if ((lead & 0xE0) == 0xC0) {
      extra = 1;
      value = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
      extra = 2;
      value = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
      extra = 3;
      value = lead & 0x07;
    }
    for (; extra > 0 && at_ < end_; --extra) {
      value = (value << 6) | (*at_++ & 0x3F);
    }
    return value;
  }

  const uint8_t *at_;
  const uint8_t *end_;
};

// Whether a prompt icon's code is one the canvas draws: A, B, X, Y, L and R.
bool drawnIcon(uint32_t code) {
  return code >= kMessageIconA && code <= kMessageIconR;
}

// The width of the line from `walk` on, at `scale`; the walk left past it.
float lineWidth(TextWalk &walk, float scale, bool &more) {
  float width = 0.0F;
  uint32_t value = 0;
  for (;;) {
    const TextWalk::Step step = walk.next(value);
    if (step == TextWalk::Step::Character) {
      width += static_cast<float>(fontGlyph(messageFont(), value).advance) * scale;
    } else if (step == TextWalk::Step::Icon) {
      width += drawnIcon(value) ? kGlyphCell * scale : 0.0F;
    } else {
      more = step == TextWalk::Step::NewLine;
      return width;
    }
  }
}

} // namespace

const uint8_t *menuMessage(int32_t number, uint32_t &length) {
  const void *file = reinterpret_cast<const void *>(kMessageManager + kMessageManagerMessages);
  const uint8_t *entry =
      guest::function<QmFindFn>(kQmFileFind)(file, static_cast<uint32_t>(number));
  if (entry == nullptr) {
    return nullptr;
  }
  const auto language =
      static_cast<uint32_t>(guest::read<int32_t>(kMessageManager + kMessageManagerLanguage));
  const uint32_t pair = kQmEntryTexts + language * kQmEntryTextSize;
  const auto offset = guest::read<uint32_t>(entry, pair);
  length = guest::read<uint32_t>(entry, pair + sizeof(uint32_t));
  return offset == 0 ? nullptr : guest::function<QmAtFn>(kQmFileAt)(file, offset);
}

bool MenuCanvas::ready() {
  if (!built_ && wanted_) {
    wanted_ = false;
    build();
  }
  return built_;
}

void MenuCanvas::build() {
  atlas_ = makeTexture(kMenuAtlasCtxb);
  font_ = loadRomTexture(kFontSheet);
  icons_ = promptSheet();
  size_t next = 0;
  for (const Pool &pool : kPools) {
    for (size_t i = 0; i < pool.layouts && next < kLayouts; ++i, ++next) {
      kinds_[next] = pool.kind;
      counts_[next] = pool.quads;
      used_[next] = 0;
      taken_[next] = false;
      made_[next] = false;
    }
  }
  ordered_ = 0;
  built_ = true;
}

void MenuCanvas::make(size_t index) {
  MenuLayout &layout = layouts_[index];
  layout.create(counts_[index]);
  // The atlas's rects are in texture units: a 1 by 1 sheet.
  if (kinds_[index] == Kind::Atlas) {
    layout.sheet(atlas_, 1.0F, 1.0F);
  } else if (kinds_[index] == Kind::Glyphs) {
    layout.sheet(font_, kFontSheetSide, kFontSheetSide);
  } else if (kinds_[index] == Kind::Icons) {
    usePromptSheet(layout, icons_);
  }
  made_[index] = true;
}

void MenuCanvas::begin(float alpha) {
  for (size_t i = 0; i < kLayouts; ++i) {
    used_[i] = 0;
    taken_[i] = false;
  }
  ordered_ = 0;
  pendingCount_ = 0;
  alpha_ = alpha;
  placing_ = {};
  walled_ = false;
}

void MenuCanvas::icon(const MenuIcon &icon, float x, float y, float size) {
  if (pendingCount_ < kPendingIcons) {
    pending_[pendingCount_++] = {icon, x, y, size};
  }
}

bool MenuCanvas::take(Kind kind, size_t &layout, uint32_t &quad) {
  if (ordered_ > 0) {
    const size_t last = order_[ordered_ - 1];
    if (kinds_[last] == kind && used_[last] < counts_[last]) {
      layout = last;
      quad = used_[last]++;
      return true;
    }
  }
  for (size_t i = 0; i < kLayouts; ++i) {
    if (built_ && kinds_[i] == kind && !taken_[i]) {
      if (!made_[i]) {
        make(i);
      }
      taken_[i] = true;
      order_[ordered_++] = i;
      layout = i;
      quad = used_[i]++;
      return true;
    }
  }
  return false;
}

void MenuCanvas::piece(const AtlasPiece &piece, float x, float y) {
  this->piece(piece, x, y, piece.width, piece.height);
}

void MenuCanvas::piece(const AtlasPiece &piece, float x, float y, float width, float height) {
  this->piece(piece, x, y, width, height, Tint{}, Tint{});
}

void MenuCanvas::piece(const AtlasPiece &piece, float x, float y, float width, float height,
                       const Tint &left, const Tint &right) {
  size_t layout = 0;
  uint32_t quad = 0;
  if (!take(Kind::Atlas, layout, quad)) {
    return;
  }
  const MenuLayout &at = layouts_[layout];
  at.cell(quad, {piece.u, piece.v}, {piece.uWidth, piece.vHeight});
  at.place(quad, atX(x - kWideMargin), atY(y), width / placing_.across, height / placing_.down);
  at.tintAcross(quad, {left.red, left.green, left.blue}, {right.red, right.green, right.blue});
}

void MenuCanvas::item(uint8_t item, float x, float y, float size) {
  size_t layout = 0;
  uint32_t quad = 0;
  if (!take(Kind::Items, layout, quad)) {
    return;
  }
  const MenuLayout &at = layouts_[layout];
  guest::function<SetIconFn>(kHudItemButtonsSetIcon)(reinterpret_cast<void *>(at.address()),
                                                     static_cast<int32_t>(quad), item);
  if (item != kItemNone) {
    // Half a pixel in from the cell's edges: drawn larger, the smoothing there reads the next
    // cell's picture, a thin line beside this one.
    at.cell(quad,
            {static_cast<float>(item % kItemColumns * kItemCell) + 0.5F,
             static_cast<float>(item / kItemColumns * kItemCell) + 0.5F},
            {kItemCell - 1.0F, kItemCell - 1.0F});
  }
  const float left = atX(x - size / 2.0F - kWideMargin);
  const float top = atY(y - size / 2.0F);
  // Square: the one tab that is scaled draws no items.
  const float side = size / placing_.across;
  if (walled_) {
    at.place(quad, left, top, side, side);
    return;
  }
  at.place(quad, static_cast<int32_t>(left), static_cast<int32_t>(top), static_cast<int32_t>(side),
           static_cast<int32_t>(side));
}

void MenuCanvas::cell(Kind kind, float u, float v, float cellSide, float x, float y, float size,
                      Ink ink) {
  size_t layout = 0;
  uint32_t quad = 0;
  if (!take(kind, layout, quad)) {
    return;
  }
  const MenuLayout &at = layouts_[layout];
  if (kind == Kind::Icons) {
    setPrompt(at, quad, static_cast<int32_t>(u), static_cast<int32_t>(v));
  } else {
    at.cell(quad, {u, v}, {cellSide, cellSide});
  }
  at.place(quad, atX(x - kWideMargin), atY(y), size / placing_.across, size / placing_.down);
  const Rgb &rgb = kind == Kind::Glyphs ? kInks[static_cast<size_t>(ink)] : kWhite;
  at.tint(quad, rgb.red, rgb.green, rgb.blue);
}

float MenuCanvas::width(int32_t message, float size) const {
  uint32_t length = 0;
  const uint8_t *text = menuMessage(message, length);
  if (text == nullptr) {
    return 0.0F;
  }
  TextWalk walk(text, length);
  float widest = 0.0F;
  bool more = true;
  while (more) {
    const float line = lineWidth(walk, size / kGlyphCell, more);
    widest = line > widest ? line : widest;
  }
  return widest;
}

float MenuCanvas::text(int32_t message, float x, float y, Align align, float size, Ink ink) {
  uint32_t length = 0;
  const uint8_t *text = menuMessage(message, length);
  if (text == nullptr) {
    return 0.0F;
  }
  const float scale = size / kGlyphCell;
  void *font = messageFont();
  TextWalk measure(text, length);
  TextWalk walk(text, length);
  float widest = 0.0F;
  bool more = true;
  for (float middle = y; more; middle += size) {
    const float line = lineWidth(measure, scale, more);
    widest = line > widest ? line : widest;
    float pen = align == Align::Left ? x : align == Align::Right ? x - line : x - line / 2.0F;
    uint32_t value = 0;
    for (TextWalk::Step step = walk.next(value);
         step == TextWalk::Step::Character || step == TextWalk::Step::Icon;
         step = walk.next(value)) {
      if (step == TextWalk::Step::Icon) {
        if (drawnIcon(value)) {
          cell(Kind::Icons,
               static_cast<float>(kMessageIconButtonsX) +
                   static_cast<float>((value - kMessageIconA) * kMessageIconCell),
               static_cast<float>(kMessageIconButtonsY), kGlyphCell, pen, middle - size / 2.0F,
               size, ink);
          pen += size;
        }
        continue;
      }
      const FontGlyph glyph = fontGlyph(font, value);
      if (value != kSpace) {
        cell(Kind::Glyphs, static_cast<float>(glyph.cell % kGlyphColumns) * kGlyphCell,
             static_cast<float>(glyph.cell / kGlyphColumns) * kGlyphCell, kGlyphCell,
             pen - static_cast<float>(glyph.left) * scale, middle - size / 2.0F, size, ink);
      }
      pen += static_cast<float>(glyph.advance) * scale;
    }
  }
  return widest;
}

uint32_t MenuCanvas::wrapLines(int32_t message, float x, float y, float width, float size, Ink ink,
                               bool draw) {
  uint32_t length = 0;
  const uint8_t *text = menuMessage(message, length);
  if (text == nullptr) {
    return 0;
  }
  // The message's characters and drawn icons in order, an icon's code with kIconBit set; its line
  // breaks as spaces.
  constexpr uint32_t kIconBit = 1U << 31;
  constexpr size_t kMost = 384;
  uint32_t units[kMost];
  size_t count = 0;
  TextWalk walk(text, length);
  uint32_t value = 0;
  for (TextWalk::Step step = walk.next(value); step != TextWalk::Step::End && count < kMost;
       step = walk.next(value)) {
    if (step == TextWalk::Step::NewLine) {
      units[count++] = kSpace;
    } else if (step == TextWalk::Step::Character) {
      units[count++] = value;
    } else if (drawnIcon(value)) {
      units[count++] = value | kIconBit;
    }
  }
  const float scale = size / kGlyphCell;
  void *font = messageFont();
  const auto advance = [&](uint32_t unit) {
    return (unit & kIconBit) != 0 ? size
                                  : static_cast<float>(fontGlyph(font, unit).advance) * scale;
  };
  uint32_t lines = 0;
  size_t start = 0;
  while (start < count) {
    while (start < count && units[start] == kSpace) {
      ++start;
    }
    if (start >= count) {
      break;
    }
    // The line runs to the last space before it would pass `width`; a word wider than that alone
    // runs over.
    size_t space = count;
    size_t end = count;
    float pen = 0.0F;
    for (size_t i = start; i < count; ++i) {
      if (units[i] == kSpace) {
        space = i;
      }
      const float step = advance(units[i]);
      if (pen + step > width && space != count) {
        end = space;
        break;
      }
      pen += step;
    }
    if (draw) {
      const float middle = y + static_cast<float>(lines) * size;
      float at = x;
      for (size_t i = start; i < end; ++i) {
        const uint32_t unit = units[i];
        if ((unit & kIconBit) != 0) {
          cell(Kind::Icons,
               static_cast<float>(kMessageIconButtonsX) +
                   static_cast<float>(((unit & ~kIconBit) - kMessageIconA) * kMessageIconCell),
               static_cast<float>(kMessageIconButtonsY), kGlyphCell, at, middle - size / 2.0F, size,
               ink);
          at += size;
          continue;
        }
        const FontGlyph glyph = fontGlyph(font, unit);
        if (unit != kSpace) {
          cell(Kind::Glyphs, static_cast<float>(glyph.cell % kGlyphColumns) * kGlyphCell,
               static_cast<float>(glyph.cell / kGlyphColumns) * kGlyphCell, kGlyphCell,
               at - static_cast<float>(glyph.left) * scale, middle - size / 2.0F, size, ink);
        }
        at += static_cast<float>(glyph.advance) * scale;
      }
    }
    ++lines;
    start = end;
  }
  return lines;
}

float MenuCanvas::wrappedText(int32_t message, float x, float y, float width, float height,
                              float size, Ink ink, bool centred) {
  // Down a half point at a time, to no less than this much of `size`.
  constexpr float kSmallest = 0.7F;
  constexpr float kStep = 0.5F;
  float fitted = size;
  while (fitted - kStep >= size * kSmallest &&
         static_cast<float>(wrapLines(message, x, y, width, fitted, ink, false)) * fitted >
             height) {
    fitted -= kStep;
  }
  if (centred) {
    const auto lines = static_cast<float>(wrapLines(message, x, y, width, fitted, ink, false));
    y -= (lines - 1.0F) * fitted / 2.0F;
  }
  wrapLines(message, x, y, width, fitted, ink, true);
  return fitted;
}

void MenuCanvas::end() {
  for (size_t i = 0; i < pendingCount_; ++i) {
    const PendingIcon &at = pending_[i];
    cell(Kind::Icons, static_cast<float>(at.icon.u), static_cast<float>(at.icon.v), kGlyphCell,
         at.x, at.y, at.size, Ink::Dark);
  }
  pendingCount_ = 0;
  for (size_t at = 0; at < ordered_; ++at) {
    const size_t i = order_[at];
    const MenuLayout &layout = layouts_[i];
    for (uint32_t quad = used_[i]; quad < counts_[i]; ++quad) {
      if (kinds_[i] == Kind::Items) {
        guest::function<SetIconFn>(kHudItemButtonsSetIcon)(
            reinterpret_cast<void *>(layout.address()), static_cast<int32_t>(quad), kItemNone);
      }
      layout.place(quad, kOffScreen, 0.0F, 0.0F, 0.0F);
    }
    layout.fade(alpha_);
  }
  const OnWall standing(walled_ ? &wall_ : nullptr);
  for (size_t i = 0; i < ordered_; ++i) {
    layouts_[order_[i]].draw();
  }
}

void MenuCanvas::split() {
  end();
  // The layouts drawn stay taken: what follows goes into others.
  ordered_ = 0;
  walled_ = false;
}

} // namespace z3dmods::oot3d
