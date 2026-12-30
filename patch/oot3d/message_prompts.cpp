// The message box's prompts from our own sheet: a text's icons and the notes on the ocarina's staff
// (decomp docs/message.md "The box's sprites"). The box makes each of its sprites once, with
// Sprite_SetQuad, from a cell of its parts sheet; overridden, a cell that is a prompt gets our
// texture and our cell for the device in use. An element hands its sprite's mesh to its models each
// frame it is drawn, in MessageElement_Update; overridden, the sprites are made anew first when the
// device, or the kind of pad, has changed.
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

namespace {

// A sprite's four corners' RGBA: every prompt is drawn as its sheet has it.
inline constexpr float kWhite[16] = {1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F,
                                     1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F};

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
  return messageBoxGame(box);
}

} // namespace z3dmods::oot3d
