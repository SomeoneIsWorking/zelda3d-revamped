// A layout of the menus' own kind (HudItemButtons, decomp docs/pause.md) built by the patch: quads
// drawn from a sheet, placed in the screen's pixels, faded and drawn by the game.
#pragma once

#include "../common/guest.hpp"
#include "game.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

class MenuLayout {
public:
  // Whether each quad has a count of its own, digits the game draws beside an item (HudCount).
  enum class Counts : uint8_t { Without, With };

  // `count` quads. A count takes about 2 KB of the game's heap for models, so only a layout that
  // shows them has them.
  void create(uint32_t count, Counts counts = Counts::Without) {
    void *memory = guest::function<NewFn>(kHeapNew)(kHudItemButtonsSize);
    layout_ = reinterpret_cast<uintptr_t>(guest::function<InitFn>(kHudItemButtonsInit)(
        memory, static_cast<int32_t>(count), kItemsKind, counts == Counts::With ? 0 : kNoCounts));
    count_ = count;
  }

  // Its quads drawn from `texture`, `width` by `height` pixels.
  void sheet(void *texture, float width, float height) const {
    auto *size = reinterpret_cast<volatile float *>(quads() + kQuadBatchTextureSize);
    size[0] = width;
    size[1] = height;
    guest::function<SetTextureFn>(kMenuModelSetTexture)(
        guest::read<void *>(layout_ + kHudItemButtonsModel), 0, texture, kLinear, kLinear,
        kClampToEdge, kClampToEdge);
  }

  // Quad `quad`'s cell in the sheet's pixels; a negative size mirrors it.
  void cell(uint32_t quad, const float (&corner)[2], const float (&size)[2]) const {
    guest::function<SetUvsFn>(kQuadBatchSetUvs)(reinterpret_cast<void *>(quads()), corner, size, 1,
                                                static_cast<int32_t>(quad));
  }

  // Quad `quad`'s square in the screen's pixels.
  void place(uint32_t quad, int32_t x, int32_t y, int32_t width, int32_t height) const {
    guest::function<SetRectFn>(kHudItemButtonsSetRect2D)(
        reinterpret_cast<void *>(layout_), static_cast<int32_t>(quad), x, y, width, height);
  }

  // Quad `quad`'s square in the screen's pixels, to the fraction of a pixel.
  void place(uint32_t quad, float x, float y, float width, float height) const {
    const float corner[2] = {x, y};
    const float size[2] = {width, height};
    guest::function<SetRectsFn>(kQuadBatchSetRects)(reinterpret_cast<void *>(quads()), corner, size,
                                                    1, static_cast<int32_t>(quad), 0.0F);
  }

  // HudItemButtons_SetRect2D sizes a count for a 42 pixel icon; node `node`'s goes at its icon's
  // corner, the ones rightmost, with `right` and `bottom` the icon's edges and `icon` its side.
  void placeCount(uint32_t node, float right, float bottom, float icon) const {
    const auto count =
        guest::read<uintptr_t>(layout_ + kHudItemButtonsCounts + node * sizeof(uint32_t));
    if (count == 0) {
      return;
    }
    const float height = icon * kDigitShare;
    const float size[2] = {height * kDigitAspect, height};
    const auto digits = guest::read<int32_t>(count + kHudCountDigits);
    for (int32_t digit = 0; digit < digits; ++digit) {
      const float corner[2] = {right - static_cast<float>(digit + 1) * size[0],
                               bottom - height + height * kDigitHang};
      guest::function<SetRectsFn>(kQuadBatchSetRects)(guest::read<void *>(count + kHudCountQuads),
                                                      corner, size, 1, digit, 0.0F);
    }
  }

  // Quad `quad`'s colour, RGB from 0 to 1 at its four corners; fade sets the alpha.
  void tint(uint32_t quad, float red, float green, float blue) const {
    auto *colors = guest::read<volatile float *>(quads() + kQuadBatchColors) + quad * kQuadFloats;
    for (uint32_t corner = 0; corner < kCorners; ++corner) {
      colors[corner * 4] = red;
      colors[corner * 4 + 1] = green;
      colors[corner * 4 + 2] = blue;
    }
  }

  // The same, one colour at its left corners and another at its right.
  void tintAcross(uint32_t quad, const float (&left)[3], const float (&right)[3]) const {
    auto *colors = guest::read<volatile float *>(quads() + kQuadBatchColors) + quad * kQuadFloats;
    for (uint32_t corner = 0; corner < kCorners; ++corner) {
      const float (&at)[3] = corner % 2 == 0 ? left : right;
      for (uint32_t part = 0; part < 3; ++part) {
        colors[corner * 4 + part] = at[part];
      }
    }
  }

  // Every quad at `alpha`, uploaded with its counts.
  void fade(float alpha) const {
    auto *at = reinterpret_cast<void *>(layout_);
    for (uint32_t quad = 0; quad < count_; ++quad) {
      guest::function<SetAlphaFn>(kHudItemButtonsSetAlpha)(at, static_cast<int32_t>(quad), alpha);
    }
    guest::function<LayoutFn>(kHudItemButtonsUpdateAmmo)(at);
  }

  void draw() const {
    guest::function<LayoutFn>(kHudItemButtonsDraw)(reinterpret_cast<void *>(layout_));
  }

  [[nodiscard]] uintptr_t address() const {
    return layout_;
  }

  [[nodiscard]] uintptr_t quads() const {
    return guest::read<uintptr_t>(layout_ + kHudItemButtonsQuads);
  }

private:
  using NewFn = void *(*)(uint32_t size);
  using InitFn = void *(*)(void *layout, int32_t count, int32_t kind, int32_t noCounts);
  using LayoutFn = void (*)(void *layout);
  using SetRectFn = void (*)(void *layout, int32_t node, int32_t x, int32_t y, int32_t width,
                             int32_t height);
  using SetUvsFn = void (*)(void *batch, const float *corner, const float *size, int32_t count,
                            int32_t first);
  using SetTextureFn = void (*)(void *model, int32_t unit, void *texture, uint16_t minFilter,
                                uint16_t magFilter, uint16_t wrapS, uint16_t wrapT);
  // The game passes floats in VFP registers; the patch is built softfp.
  // NOLINTNEXTLINE(modernize-use-using): only a typedef takes the calling convention.
  typedef void (*SetAlphaFn)(void *layout, int32_t node, float alpha)
      __attribute__((pcs("aapcs-vfp")));

  // NOLINTNEXTLINE(modernize-use-using): only a typedef takes the calling convention.
  typedef void (*SetRectsFn)(void *batch, const float *corner, const float *size, int32_t count,
                             int32_t first, float z) __attribute__((pcs("aapcs-vfp")));

  // A count's digit, the game's 11 by 12 cell, drawn half an icon tall at the icon's bottom right
  // and hanging a third of a digit below it.
  static constexpr float kDigitAspect = 11.0F / 12.0F;
  static constexpr float kDigitShare = 0.5F;
  static constexpr float kDigitHang = 1.0F / 3.0F;
  // A quad's colours in QuadBatch.colors: four corners' RGBA.
  static constexpr uint32_t kCorners = 4;
  static constexpr uint32_t kQuadFloats = kCorners * 4;
  // HudItemButtons_Init's kind for a layout of items.
  static constexpr int32_t kItemsKind = 0;
  // Its noCounts for quads without counts that draw their sheet: it makes counts for 0 alone, and
  // for 1 alone it draws the quads as the icons' plain white.
  static constexpr int32_t kNoCounts = 2;
  // GL_LINEAR and GL_CLAMP_TO_EDGE, as ItemMenu_Init binds the screen's sheet.
  static constexpr uint16_t kLinear = 0x2601;
  static constexpr uint16_t kClampToEdge = 0x812F;

  uintptr_t layout_ = 0;
  uint32_t count_ = 0;
};

// A quad's alpha in a batch of the game's: a screen's fade, read from a quad it always draws.
inline float quadAlpha(uintptr_t batch, uint32_t quad) {
  // Four corners' RGBA a quad; the first corner's alpha.
  constexpr uint32_t kQuadBytes = 16 * sizeof(float);
  constexpr uint32_t kAlpha = 3 * sizeof(float);
  return guest::read<float>(guest::read<uintptr_t>(batch + kQuadBatchColors) + quad * kQuadBytes +
                            kAlpha);
}

} // namespace z3dmods::oot3d
