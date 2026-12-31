// Pictures are made `ItemIcon`s whose picture element is pointed at the atlas's texture (decomp
// docs/ui.md "Elements"), texts bare `QuestPlate` titles or `Telop` texts, icons `ItemIcon`s,
// faces the notebook's `ChrIconButton`s held at a frame (docs/ui.md "Making layouts"); each pool's
// layouts are made on first use and kept.
#include "menu_canvas.hpp"

#include "../common/guest.hpp"
#include "ui_widget.hpp"

namespace z3dmods::mm3d {
namespace {

using FindIdFn = uint32_t (*)(uintptr_t names, const char *name);
using CreateFn = void *(*)(uintptr_t manager, uint32_t id, uint32_t flags);
using SetMessageFn = int32_t (*)(void *unused, uint8_t *pane, int32_t message, int32_t, int32_t,
                                 int32_t, int32_t);
using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);

inline constexpr const char *kIconLayout = "Joker.Main.ItemIcon";
inline constexpr const char *kFaceLayout = "Joker.Main.Play.SubMenu.ChrIconButton";
// The face's players and the animations they hold at a frame, and the button's A prompt.
inline constexpr const char *kFacePlayer = "change";
inline constexpr const char *kFaceAnim = "char_change_anim";
inline constexpr const char *kMarkPlayer = "frame";
inline constexpr const char *kMarkAnim = "switch_chr_frame_anim";
inline constexpr const char *kFacePrompt = "disp_a_icon_n";
inline constexpr const char *kFaceClock = "icon_clock_g";
// The face button across at scale 1.
inline constexpr float kFaceSize = 40.0F;
using FindPlayerFn = void *(*)(void *layout, const char *name);
using FindAnimFn = void *(*)(void *layout, const char *name);
using SetAnimFn = void (*)(void *player, void *anim);
typedef void (*SetFrameFn)(void *player, float frame) __attribute__((pcs("aapcs-vfp")));
// AnimPlayer's speed: 0 holds the frame set.
inline constexpr uint32_t kAnimPlayerSpeed = 0x14;
inline constexpr const char *kPicturePane = "item_icon_pane";
// The game's layouts a text is drawn with, by room, and the text's height at scale 1 in points.
struct TextLayout {
  const char *layout;
  const char *pane;
  const char *const *hidden;
  size_t hiddenCount;
  // A group of the text's that starts hidden, or null.
  const char *shown;
  float size;
};
// The quest plate's title, its other parts hidden.
inline constexpr const char *kLineHidden[] = {
    "text_new",  "e_quest_num_next_g",   "e_quest_num_effect_g", "e_quest_num_g",
    "char_seal", "quest_plate_selected", "quest_plate_default",  "category_color_sheet_g"};
// The time telop's text (decomp docs/ui.md "Elements": its room is 128) without the plate.
inline constexpr const char *kParagraphHidden[] = {"plate"};
inline constexpr TextLayout kTextLayouts[] = {
    {"Joker.Main.Play.SubMenu.QuestPlate", "e_quest_title_pane", kLineHidden,
     sizeof(kLineHidden) / sizeof(kLineHidden[0]), nullptr, 16.0F},
    {"Joker.Main.Telop", "e_time_telop_text", kParagraphHidden,
     sizeof(kParagraphHidden) / sizeof(kParagraphHidden[0]), "e_time_telop_text_anim", 16.0F}};
// The item icon's picture across at scale 1.
inline constexpr float kIconSize = 42.0F;
// A step that prints a new message whole: the plate's printer reveals it over the steps given.
inline constexpr float kPrintAll = 1000.0F;
// Each ink's colour index and colour. The game's text renderer keeps one colour an index until it
// flushes, so an index stands for one colour on every text (decomp docs/ui.md "Elements"). Messages
// use 0 to 8: 0 is their body, 7 only message boxes'. A colour with `own` clear is the game's.
struct InkColour {
  int32_t index;
  float r;
  float g;
  float b;
  bool own = true;
};
inline constexpr InkColour kInks[] = {{0, 58.0F, 40.0F, 28.0F},     {9, 150.0F, 130.0F, 105.0F},
                                      {7, 236.0F, 224.0F, 196.0F},  {8, 255.0F, 255.0F, 255.0F},
                                      {6, 30.0F, 31.0F, 18.0F},     {1, 0.0F, 0.0F, 0.0F, false},
                                      {3, 0.0F, 0.0F, 0.0F, false}, {5, 0.0F, 0.0F, 0.0F, false}};
// The game's line alignment for each Align.
inline constexpr int32_t kLines[] = {kTextAlignLeft, kTextAlignCentre, kTextAlignRight};
// The frame the item screens give an empty slot (ItemScreen_FillSlots).
inline constexpr uint8_t kEmptyFrame = 0xB4;

uint32_t layoutId(const char *name) {
  return guest::function<FindIdFn>(kLayoutManagerFindId)(kLayoutManager + 4, name);
}

void *create(uint32_t id) {
  return guest::function<CreateFn>(kLayoutManagerCreate)(kLayoutManager, id, kLayoutCreateFlags);
}

uint8_t *element(void *layout, const char *pane) {
  return guest::read<uint8_t *>(ui::find(layout, pane), kUiPaneElement);
}

// UiWidget_SetMessage parses into play's message box's set, which the box prints from: its own
// message is set again while it is up. Before it first opens it has no text state to set (decomp
// docs/message.md "Parsing").
void restoreWindowMessage() {
  auto *window =
      guest::read<uint8_t *>(guest::function<uint8_t *(*)()>(kMessageMgrGet)(), kMessageMgrWindow);
  if (guest::read<uint32_t>(window, kMessageWindowState) == 0) {
    return;
  }
  guest::function<int32_t (*)(void *, uint32_t, int32_t)>(kMessageWindowSetText)(
      window, guest::read<uint32_t>(window, kMessageWindowTextId), 0);
}

void writeRect(uint8_t *at, uint32_t offset, float a, float b, float c, float d) {
  guest::write(at, offset, a);
  guest::write(at, offset + 4, b);
  guest::write(at, offset + 8, c);
  guest::write(at, offset + 12, d);
}

// Takes the icon's picture half a pixel of the game's sheet in from its cell's edges: drawn larger,
// the smoothing there reads the next cell's picture, a thin line beside this one. `within` is the
// area it was last given, which the game writes anew only as the icon changes.
void insideCell(void *icon, float (&within)[4]) {
  uint8_t *picture = element(icon, kPicturePane);
  float area[4];
  bool given = true;
  for (uint32_t i = 0; i < 4; ++i) {
    area[i] = guest::read<float>(picture, kPictureUv + i * sizeof(float));
    given = given && area[i] == within[i];
  }
  if (given) {
    return;
  }
  // The sheet has a pixel a point.
  constexpr float kHalf = 0.5F / kIconSize;
  within[0] = area[0] + area[2] * kHalf;
  within[1] = area[1] + area[3] * kHalf;
  within[2] = area[2] * (1.0F - 2.0F * kHalf);
  within[3] = area[3] * (1.0F - 2.0F * kHalf);
  writeRect(picture, kPictureUv, within[0], within[1], within[2], within[3]);
}

} // namespace

// The default is over the item screens' title bar, which queue 3 holds at orders 0 and 1.
void MenuCanvas::begin(void *manager, uint32_t after) {
  manager_ = manager;
  into(kDrawQueueTop3, after);
  usedPictures_ = 0;
  usedIcons_ = 0;
  usedFaces_ = 0;
  clearWalls();
  walled_ = false;
  wallNew_ = false;
  if (!tried_) {
    tried_ = true;
    made_ = make();
  }
}

void MenuCanvas::into(uint32_t drawQueue, uint32_t after) {
  queue_ = drawQueue;
  order_ = after + 1;
}

void MenuCanvas::standOn(const WallMatrix *wall) {
  wallNew_ = wallNew_ || walled_ || wall != nullptr;
  walled_ = wall != nullptr;
  if (walled_) {
    wall_ = *wall;
  }
}

bool MenuCanvas::make() {
  guest::function<void *(*)(void *, const void *, uint32_t, uint32_t)>(kTextureInitFromCtxb)(
      texture_, kMenuAtlasCtxb, 0, 0);
  if (layoutId(kIconLayout) == kLayoutIdNone || layoutId(kFaceLayout) == kLayoutIdNone) {
    return false;
  }
  for (const TextLayout &kind : kTextLayouts) {
    if (layoutId(kind.layout) == kLayoutIdNone) {
      return false;
    }
  }
  return true;
}

// Each in the first order from the last one with room, so later parts draw over earlier ones.
void MenuCanvas::queue(void *layout) {
  const uint8_t *list =
      guest::read<uint8_t *>(manager_, kLayoutDrawManagerLists + queue_ * sizeof(uint32_t));
  while (order_ < kLayoutDrawOrders &&
         guest::read<uint32_t>(list, kLayoutDrawListCounts + order_ * sizeof(uint32_t)) >=
             kLayoutDrawOrderCapacity) {
    ++order_;
  }
  if (order_ == kLayoutDrawOrders) {
    return;
  }
  if (wallNew_) {
    standFrom(layout, walled_ ? &wall_ : nullptr);
    wallNew_ = false;
  }
  guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(
      manager_, layout, static_cast<int32_t>(queue_), static_cast<int32_t>(order_));
}

void MenuCanvas::layout(void *layout) {
  if (layout != nullptr) {
    queue(layout);
  }
}

void MenuCanvas::piece(const AtlasPiece &piece, float x, float y) {
  this->piece(piece, x, y, piece.width, piece.height);
}

void MenuCanvas::piece(const AtlasPiece &piece, float x, float y, float width, float height) {
  void *layout = nullptr;
  if (uint8_t *picture = this->picture(piece, x, y, width, height, layout); picture != nullptr) {
    // Its own colours: none is taken but the first's alpha.
    guest::write<uint8_t>(picture, kPictureNoColour, 1);
    queue(layout);
  }
}

void MenuCanvas::piece(const AtlasPiece &piece, float x, float y, float width, float height,
                       const Tint &left, const Tint &right) {
  void *layout = nullptr;
  uint8_t *picture = this->picture(piece, x, y, width, height, layout);
  if (picture == nullptr) {
    return;
  }
  const bool one = left.red == right.red && left.green == right.green && left.blue == right.blue;
  guest::write<uint8_t>(picture, kPictureNoColour, 0);
  guest::write<uint8_t>(picture, kPictureOneColour, one ? 1 : 0);
  // The top left, the top right, the bottom left and the bottom right.
  constexpr uint32_t kCorners = 4;
  constexpr uint32_t kColour = 4 * sizeof(float);
  for (uint32_t corner = 0; corner < kCorners; ++corner) {
    const Tint &tint = corner % 2 == 0 ? left : right;
    writeRect(picture, kPictureColours + corner * kColour, tint.red, tint.green, tint.blue, 1.0F);
  }
  queue(layout);
}

uint8_t *MenuCanvas::picture(const AtlasPiece &piece, float x, float y, float width, float height,
                             void *&out) {
  if (!made_ || usedPictures_ == kPictures) {
    return nullptr;
  }
  void *&layout = pictures_[usedPictures_++];
  if (layout == nullptr) {
    layout = create(layoutId(kIconLayout));
    if (layout == nullptr) {
      return nullptr;
    }
    guest::function<void (*)(void *, uint32_t)>(kItemIconShowCount)(layout, 0);
  }
  out = layout;
  // The picture's offset is its top left from the root.
  ui::place(ui::root(layout), x, y, 1.0F);
  ui::calc(layout, 0.0F);
  uint8_t *picture = element(layout, kPicturePane);
  guest::write<void *>(picture, kPictureTexture, texture_);
  guest::write(picture, kPictureOffset, 0.0F);
  guest::write(picture, kPictureOffset + 4, 0.0F);
  guest::write(picture, kPictureSize, width);
  guest::write(picture, kPictureSize + 4, height);
  writeRect(picture, kPictureUv, piece.u, piece.v, piece.uWidth, piece.vHeight);
  return picture;
}

uint8_t itemIconFrame(uint8_t item) {
  return item == kItemIconNone ? kEmptyFrame
                               : guest::function<uint8_t (*)(uint32_t)>(kItemIconFrameOf)(item);
}

void *MenuCanvas::nextIcon() {
  if (!made_ || usedIcons_ == kIcons) {
    return nullptr;
  }
  void *&icon = icons_[usedIcons_++];
  if (icon == nullptr) {
    icon = create(layoutId(kIconLayout));
  }
  return icon;
}

void MenuCanvas::icon(uint8_t frame, float x, float y, float size) {
  void *icon = nextIcon();
  if (icon == nullptr) {
    return;
  }
  guest::function<void (*)(void *, uint32_t)>(kItemIconSetFrame)(icon, frame);
  guest::function<void (*)(void *, uint32_t)>(kItemIconShowCount)(icon, 0);
  ui::place(ui::root(icon), x, y, size / kIconSize);
  ui::calc(icon, 0.0F);
  insideCell(icon, areas_[usedIcons_ - 1]);
  queue(icon);
}

void MenuCanvas::item(uint8_t item, float x, float y, float size, bool count) {
  void *icon = nextIcon();
  if (icon == nullptr) {
    return;
  }
  guest::function<void (*)(void *, uint32_t)>(kItemIconSetFrame)(icon, itemIconFrame(item));
  guest::function<void (*)(void *, uint32_t)>(kItemIconShowCount)(icon, count ? 1 : 0);
  if (count) {
    guest::function<void (*)(void *, int32_t)>(kItemIconSetCount)(
        icon, guest::function<uint8_t (*)(uint32_t)>(kInventoryGetAmmo)(item));
    guest::function<void (*)(void *, uint32_t)>(kItemScreenCountColor)(icon, item);
  }
  ui::place(ui::root(icon), x, y, size / kIconSize);
  ui::calc(icon, 0.0F);
  insideCell(icon, areas_[usedIcons_ - 1]);
  queue(icon);
}

void MenuCanvas::face(uint8_t frame, uint8_t mark, bool clock, float x, float y, float size) {
  if (!made_ || usedFaces_ == kFaces) {
    return;
  }
  Face &face = faces_[usedFaces_++];
  if (face.layout == nullptr) {
    void *layout = create(layoutId(kFaceLayout));
    if (layout == nullptr) {
      return;
    }
    const auto findPlayer = guest::function<FindPlayerFn>(kUiLayoutFindPlayer);
    const auto findAnim = guest::function<FindAnimFn>(kUiLayoutFindAnim);
    face.change = findPlayer(layout, kFacePlayer);
    face.mark = findPlayer(layout, kMarkPlayer);
    guest::function<SetAnimFn>(kAnimPlayerSetAnim)(face.change, findAnim(layout, kFaceAnim));
    guest::function<SetAnimFn>(kAnimPlayerSetAnim)(face.mark, findAnim(layout, kMarkAnim));
    guest::write(static_cast<uint8_t *>(face.change), kAnimPlayerSpeed, 0.0F);
    guest::write(static_cast<uint8_t *>(face.mark), kAnimPlayerSpeed, 0.0F);
    if (uint8_t *prompt = ui::find(layout, kFacePrompt); prompt != nullptr) {
      ui::setVisible(prompt, false);
    }
    face.clock = ui::find(layout, kFaceClock);
    face.layout = layout;
  }
  if (face.clock != nullptr) {
    ui::setVisible(face.clock, clock);
  }
  guest::function<SetFrameFn>(kAnimPlayerSetFrame)(face.change, static_cast<float>(frame));
  guest::function<SetFrameFn>(kAnimPlayerSetFrame)(face.mark, static_cast<float>(mark));
  ui::place(ui::root(face.layout), x, y, size / kFaceSize);
  ui::calc(face.layout, 0.0F);
  queue(face.layout);
}

namespace {

// The pens' span from the first glyph to the last, and one mean advance for the last glyph.
float laidOutWidth(const uint8_t *words) {
  const auto count = guest::read<int32_t>(words, kTextGlyphCount);
  if (count <= 0) {
    return 0.0F;
  }
  const auto *glyphs = guest::read<const uint8_t *>(words, kTextGlyphs);
  float left = 0.0F;
  float right = 0.0F;
  for (int32_t i = 0; i < count; ++i) {
    const auto x = guest::read<float>(glyphs + i * kTextGlyphSize, kTextGlyphX);
    left = i == 0 || x < left ? x : left;
    right = i == 0 || x > right ? x : right;
  }
  return count > 1 ? (right - left) * static_cast<float>(count) / static_cast<float>(count - 1)
                   : 0.0F;
}

} // namespace

float MenuCanvas::text(MenuText &text, int32_t message, float x, float y, Align align, float size,
                       Ink ink, float most) {
  if (!made_) {
    return 0.0F;
  }
  const TextLayout &kind = kTextLayouts[static_cast<size_t>(text.room_)];
  if (text.layout_ == nullptr) {
    text.layout_ = create(layoutId(kind.layout));
    if (text.layout_ == nullptr) {
      return 0.0F;
    }
    for (size_t i = 0; i < kind.hiddenCount; ++i) {
      if (uint8_t *widget = ui::find(text.layout_, kind.hidden[i]); widget != nullptr) {
        ui::setVisible(widget, false);
      }
    }
    if (kind.shown != nullptr) {
      ui::setVisible(ui::find(text.layout_, kind.shown), true);
    }
    text.pane_ = ui::find(text.layout_, kind.pane);
    uint8_t *words = guest::read<uint8_t *>(text.pane_, kUiPaneElement);
    guest::write(words, kTextShadow, 0.0F);
    guest::write(words, kTextShadow + 4, 0.0F);
    for (const InkColour &colour : kInks) {
      if (colour.own) {
        writeRect(words, kTextColours + colour.index * kTextColourSize, colour.r / 255.0F,
                  colour.g / 255.0F, colour.b / 255.0F, 1.0F);
      }
    }
  }
  uint8_t *words = guest::read<uint8_t *>(text.pane_, kUiPaneElement);
  float step = 0.0F;
  if (text.message_ != message || text.align_ != align || text.ink_ != ink) {
    text.message_ = message;
    text.align_ = align;
    text.ink_ = ink;
    step = kPrintAll;
    // Its third argument is the message's default colour index.
    guest::function<SetMessageFn>(kUiWidgetSetMessage)(nullptr, text.pane_, message,
                                                       kInks[static_cast<size_t>(ink)].index, 1, 0,
                                                       kLines[static_cast<size_t>(align)]);
    restoreWindowMessage();
  }
  // The root moved so the box's left edge, middle or right edge is on x, and a paragraph's first
  // glyph's top on y: the game centres the lines in the box.
  const float whole = laidOutWidth(words);
  const float asked = size / kind.size;
  const float scale = most > 0.0F && whole * asked > most ? most / whole : asked;
  const float boxLeft = guest::read<float>(words, kTextOffset);
  const float boxWidth = guest::read<float>(words, kTextBox);
  const float along = align == Align::Left ? 0.0F : align == Align::Centre ? 0.5F : 1.0F;
  float top = 0.0F;
  if (text.room_ == TextRoom::Paragraph && guest::read<int32_t>(words, kTextGlyphCount) > 0) {
    top = guest::read<float>(guest::read<uint8_t *>(words, kTextGlyphs), kTextGlyphY) * scale;
  }
  ui::place(ui::root(text.layout_), x - (boxLeft + boxWidth * along) * scale, y - top, scale);
  ui::calc(text.layout_, step);
  queue(text.layout_);
  return whole * scale;
}

} // namespace z3dmods::mm3d
