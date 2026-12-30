// The message box's prompts from our own sheet: a text's icons and the notes on the ocarina's staff
// (decomp docs/message.md "The box's sprites"). The box makes each of its sprites once, with
// Sprite_SetQuad, from a cell of its parts sheet; overridden, a cell that is a prompt gets our
// texture and our cell for the device in use. An element hands its sprite's mesh to its models each
// frame it is drawn, in MessageElement_Update; overridden, the sprites are made anew first when the
// device, or the kind of pad, has changed.
//
// The game's icon codes end where the staff's series begin, so ours, from kOwnIcons on, are found
// apart: each plays the first icon's series over a sprite of its own, which the box is given with
// its others.
#include "../common/guest.hpp"
#include "prompts.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::oot3d {

// The game's own, from hooks.s. It passes floats in VFP registers; the patch is built softfp.
#define Z3D_VFP __attribute__((pcs("aapcs-vfp")))
Z3D_VFP void setSpriteQuadGame(void *sprite, void *texture, int32_t added, const float *colors,
                               float middleX, float middleY, float width, float height, float left,
                               float top, float right, float bottom, int32_t smooth);
Z3D_VFP void messageElementGame(void *element, float time);
int32_t messageBoxGame(void *box);

Z3D_VFP void setSpriteQuad(void *sprite, void *texture, int32_t added, const float *colors,
                           float middleX, float middleY, float width, float height, float left,
                           float top, float right, float bottom, int32_t smooth);
Z3D_VFP void updateMessageElement(void *element, float time);
int32_t initMessageBox(void *box);
const void *iconSeries(const void *file, uint32_t series, uint32_t *size);

namespace {

// A sprite's four corners' RGBA: every prompt is drawn as its sheet has it.
inline constexpr float kWhite[16] = {1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F,
                                     1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F};

// Our icon codes in the messages (sets/text, code 0x24), by the cells that name their prompts
// (sets/hud/oot3d-prompts.json): what aims and what shoots.
inline constexpr uint32_t kOwnIcons = 0x40;
inline constexpr int32_t kOwnCells[][2] = {{224, 80}, {240, 80}};
inline constexpr size_t kOwnCount = sizeof(kOwnCells) / sizeof(kOwnCells[0]);
// Their sprites in the box, past the file's.
inline constexpr uint32_t kOwnSprites = 200;

class BoxPrompts {
public:
  // Before the box makes its sprites: our sheet is read with its own two.
  void open(uintptr_t box) {
    parts_ = box + kMessageBoxParts;
    count_ = 0;
    column_ = promptColumn();
    sheet_ = promptSheet();
  }

  // Whether a sprite of `texture` whose cell starts at `left` and `top` of it, and is `width` and
  // `height` of the text's pixels, is a prompt; it is made of ours.
  bool take(void *sprite, uintptr_t texture, float middleX, float middleY, float width,
            float height, float left, float top) {
    const auto u = static_cast<int32_t>(left * static_cast<float>(kMessageIconSheetWidth) + 0.5F);
    const auto v = static_cast<int32_t>(top * static_cast<float>(kMessageIconSheetHeight) + 0.5F);
    if (texture != parts_ || width != kSide || height != kSide || count_ == kMost ||
        !hasPrompt(u, v)) {
      return false;
    }
    prompts_[count_] = {sprite, middleX, middleY, static_cast<int16_t>(u), static_cast<int16_t>(v)};
    make(prompts_[count_++]);
    return true;
  }

  // After the box has made its own sprites, the icons first: ours, in the same memory and standing
  // on the line as those do.
  void addOwn(uintptr_t box) {
    using Alloc = void *(*)(uintptr_t, uint32_t);
    const auto alloc = guest::function<Alloc>(
        guest::read<uint32_t>(guest::read<uint32_t>(box) + kMessageBoxAlloc));
    if (count_ == 0) {
      return;
    }
    for (size_t i = 0; i < kOwnCount && count_ < kMost; ++i) {
      void *sprite = alloc(box, kSpriteSize);
      if (sprite == nullptr) {
        return;
      }
      guest::function<void (*)(void *)>(kSpriteInit)(sprite);
      prompts_[count_] = {sprite, prompts_[0].middleX, prompts_[0].middleY,
                          static_cast<int16_t>(kOwnCells[i][0]),
                          static_cast<int16_t>(kOwnCells[i][1])};
      make(prompts_[count_++]);
      guest::write(box + kMessageBoxSprites + (kOwnSprites + i) * sizeof(uint32_t), sprite);
    }
  }

  void follow() {
    if (const int32_t column = promptColumn(); column != column_) {
      column_ = column;
      for (size_t i = 0; i < count_; ++i) {
        make(prompts_[i]);
      }
    }
  }

private:
  static constexpr float kSide = kMessageIconCell;
  // Of the box's 256 sprites, its file has 35 that are prompts.
  static constexpr size_t kMost = 48;
  struct Prompt {
    void *sprite;
    float middleX;
    float middleY;
    int16_t u;
    int16_t v;
  };

  void make(const Prompt &prompt) {
    const PromptCorner corner = promptCorner(prompt.u, prompt.v);
    const float left = corner.u / kPromptSheetSize[0];
    const float top = corner.v / kPromptSheetSize[1];
    setSpriteQuadGame(prompt.sprite, sheet_, 0, kWhite, prompt.middleX, prompt.middleY, kSide,
                      kSide, left, top, left + kSide / kPromptSheetSize[0],
                      top + kSide / kPromptSheetSize[1], 1);
  }

  uintptr_t parts_ = 0;
  Prompt prompts_[kMost] = {};
  size_t count_ = 0;
  int32_t column_ = 0;
  void *sheet_ = nullptr;
};

constinit BoxPrompts boxPrompts;
// Our icons' series: the first icon's, each with its own sprite.
alignas(4) constinit uint8_t ownSeries[kOwnCount][kIconSeriesSize] = {};

} // namespace

// Sprite_SetQuad, overridden (hooks.s sprite_quad).
void setSpriteQuad(void *sprite, void *texture, int32_t added, const float *colors, float middleX,
                   float middleY, float width, float height, float left, float top, float right,
                   float bottom, int32_t smooth) {
  if (!boxPrompts.take(sprite, reinterpret_cast<uintptr_t>(texture), middleX, middleY, width,
                       height, left, top)) {
    setSpriteQuadGame(sprite, texture, added, colors, middleX, middleY, width, height, left, top,
                      right, bottom, smooth);
  }
}

// MessageElement_Update, overridden (hooks.s message_element).
void updateMessageElement(void *element, float time) {
  boxPrompts.follow();
  messageElementGame(element, time);
}

// MessageBox_Init, overridden (hooks.s message_box_init).
int32_t initMessageBox(void *box) {
  boxPrompts.open(reinterpret_cast<uintptr_t>(box));
  const int32_t made = messageBoxGame(box);
  boxPrompts.addOwn(reinterpret_cast<uintptr_t>(box));
  return made;
}

// QanFile_Find as MessageBox_SetText asks it for an icon's series (hooks.s icon_series).
const void *iconSeries(const void *file, uint32_t series, uint32_t *size) {
  const auto find =
      guest::function<const void *(*)(const void *, uint32_t, uint32_t *)>(kQanFileFind);
  const uint32_t own = series - kMessageIconSeries - kOwnIcons;
  if (own >= kOwnCount) {
    return find(file, series, size);
  }
  const auto *first = static_cast<const uint8_t *>(find(file, kMessageIconSeries, size));
  if (first == nullptr) {
    return nullptr;
  }
  uint8_t *made = ownSeries[own];
  for (uint32_t i = 0; i < kIconSeriesSize; ++i) {
    made[i] = first[i];
  }
  const uint32_t sprite = kOwnSprites + own;
  guest::write(made, kIconSeriesFirstValue, static_cast<float>(sprite));
  guest::write(made, kIconSeriesFirst, sprite);
  guest::write(made, kIconSeriesLastValue, static_cast<float>(sprite));
  guest::write(made, kIconSeriesLast, sprite);
  return made;
}

} // namespace z3dmods::oot3d
