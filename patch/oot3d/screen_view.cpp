// The top screen's picture as wide and as tall as the window (patch/common/view.hpp): the game's
// projections squeezed so that its buffer holds the whole view. The scene shows more at the sides
// or above and below, and what the game places in the screen's pixels keeps its size about the
// view's middle; what lies in a corner is moved there by what draws it (minimap.hpp,
// menu_quads.hpp, ocarina_touch.hpp). Culling and what follows a place in the scene read the
// squeezed projection as the game does. The touch screen's pages are one_screen.cpp's (decomp
// docs/camera.md "The view's projections", docs/frame.md "The screens").
#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's own, from hooks.s.
void applyPerspectiveGame(void *view, int32_t flags);
void applyViewGame(void *view, int32_t mask);
void begin2DGame(void *renderer, float *camera, void *position);
__attribute__((pcs("aapcs-vfp"))) void drawFlarePieceGame(void *flare, const float *place,
                                                          int32_t piece, float size, float alpha);

namespace {

// A projection's row, of a row-major 4x4 matrix.
inline constexpr int kRow = 4;
// View_ApplyTo's masks that build projections, in the mask's own place or a flag's.
inline constexpr uint32_t kApplyProjection = 4U | 8U;
inline constexpr uint32_t kMaskForced = 4;

void scaleRow(float *row, float scale) {
  for (int i = 0; i < kRow; ++i) {
    row[i] *= scale;
  }
}

void scaleProjections(void *view, float across, float down) {
  constexpr uint32_t kProjections[] = {kViewProjection, kViewFarProjection, kViewFixedProjection};
  for (const uint32_t field : kProjections) {
    auto *projection = reinterpret_cast<float *>(static_cast<uint8_t *>(view) + field);
    scaleRow(projection, across);
    scaleRow(projection + kRow, down);
  }
}

} // namespace

// View_ApplyPerspective, overridden: the scene's projections as wide and tall as the view.
void applyPerspective(void *gameView, int32_t flags) {
  applyPerspectiveGame(gameView, flags);
  const float scale = view().sceneScale();
  scaleProjections(gameView, view().squeezeX() * scale, view().squeezeY() * scale);
}

// View_ApplyTo, overridden: a scene transition is a wipe made for the canvas's shape, so it covers
// the view.
void applyViewTo(void *gameView, int32_t mask) {
  applyViewGame(gameView, mask);
  const auto asked = static_cast<uint32_t>(mask);
  const uint32_t applied =
      (guest::read<uint8_t>(gameView, kViewFlags) & asked) | (asked >> kMaskForced);
  if ((applied & kApplyProjection) != 0) {
    const float cover = view().cover();
    scaleProjections(gameView, view().squeezeX() * cover, view().squeezeY() * cover);
  }
}

// Renderer_Begin2D, overridden: what is placed in the top screen's pixels, its size kept. The
// matrices are the game's, kept from frame to frame, so they are put back; the screen lies on its
// side, so clip x is the screen's down.
void begin2D(void *renderer, float *camera, void *position) {
  float kept[2 * kRow];
  for (int i = 0; i < 2 * kRow; ++i) {
    kept[i] = camera[i];
  }
  scaleRow(camera, view().squeezeY());
  scaleRow(camera + kRow, view().squeezeX());
  begin2DGame(renderer, camera, position);
  for (int i = 0; i < 2 * kRow; ++i) {
    camera[i] = kept[i];
  }
}

// LensFlare_DrawPiece, overridden: the game finds the sun in the picture as if it were the canvas,
// and draws the flare in the canvas's pixels.
__attribute__((pcs("aapcs-vfp"))) void drawFlarePiece(void *flare, const float *place,
                                                      int32_t piece, float size, float alpha) {
  constexpr float kMiddleX = kCanvasWidth / 2.0F;
  constexpr float kMiddleY = kCanvasHeight / 2.0F;
  const float at[] = {kMiddleX + (place[0] - kMiddleX) / view().squeezeX(),
                      kMiddleY + (place[1] - kMiddleY) / view().squeezeY(), place[2]};
  drawFlarePieceGame(flare, at, piece, size, alpha);
}

} // namespace z3dmods::oot3d
