// The touch screen's menus on the top screen: The One Screen draws them there through a viewport of
// the top screen's middle 320 pixels, so nothing can reach its corners. While file select or a
// pause screen is up its viewport takes the whole top screen (Presentation_Target and glViewport,
// overridden) and the touch screen's projection spans x -40 to 360 to match: everything
// stays where it was, the backdrop is spread over the width, and what is moved past the touch
// screen's edges shows: BACK, cornered by FileChoose_InitQuads and Dialog_InitQuads, overridden
// here, and by the pause screens (pause_screens.cpp; decomp docs/file_select.md, docs/pause.md).
#include "../common/guest.hpp"
#include "game.hpp"
#include "menu_quads.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Camera2D_SetMatrices, from hooks.s.
void setMatricesGame(void *camera, float *projection, const float *view);

// The game's FileChoose_InitQuads and Dialog_InitQuads, its fade primitive (FUN_003339e8) and
// glViewport, and The One Screen's Presentation_Target, Presentation_DrawQueued and
// tos_common_backdrop, from hooks.s.
void fileChooseGame();
void dialogGame();
void fadePrimitiveGame(void *queue, uint32_t lane, const float *rgba, uint32_t order);
void viewportGame(int x, int y, int width, int height);
void presentationTargetGame(void *renderer, uint32_t command);
void drawQueuedGame(void *node, void (*draw)(void *node));
void backdropGame(void *model, void (*draw)(void *model));

namespace {

// File select's and a dialog's BACK's two quads and BACK lit's three.
inline constexpr uint32_t kBackQuads = 2;
inline constexpr uint32_t kBackLitQuads = 3;

using FadeFn = void (*)(void *queue, uint32_t lane, const float *rgba, uint32_t order);

// The projection's row for clip y, of a 4x4 row-major matrix; x is the touch screen's across.
inline constexpr int kClipYScale = 4;
inline constexpr int kClipYOffset = 7;
inline constexpr int kMatrixFloats = 16;
// The touch screen's projection's clip y scale: clip y = 1 - x / 160.
inline constexpr float kTouchClipYScale = -2.0F / kTouchWidth;
// The One Screen's own state (its source at 891b60e, read against its code in the set): `closing`
// (frontend/owner.c), which Frontend_RequestClose (0x6122C0) sets and which ends its swap of the
// screens, and `foregroundFrame` (render/presentation.c), which Presentation_Target (0x616154)
// writes at the top screen's target (0x6161E8, 0x616290) and which sends the touch screen's
// pass over the top screen's own, as for file select.
inline constexpr uintptr_t kTosClosing = 0x635A5C;
inline constexpr uintptr_t kTosForegroundFrame = 0x64B828;
inline constexpr uint32_t kTargetTop = 0x400;
// The top screen's rows The One Screen gives a touch screen it draws there.
inline constexpr int kTouchFirstRow = 40;
inline constexpr int kTouchRows = 320;
// A model's transform's x scale and x offset.
inline constexpr uint32_t kScaleX = kMenuBackdropTransform;
inline constexpr uint32_t kOffsetX = kMenuBackdropTransform + 3 * sizeof(float);

bool fileSelectUp() {
  return guest::read<int32_t>(kSaveContext + kSaveGameMode) == kGameModeFileSelect &&
         guest::read<uint32_t>(kFileChoose + kFileChooseActive) != 0;
}

bool pauseUp() {
  return guest::read<int32_t>(kItemMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kGearMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kSaveMenuState) != kMenuScreenClosed;
}

bool widened() {
  return fileSelectUp() || pauseUp();
}

// Which of The One Screen's passes is binding a viewport: Presentation_Target's binding of a
// screen, or Presentation_DrawQueued's of a file select fade.
enum class Binding : uint8_t { None, Target, Fade };
constinit Binding binding = Binding::None;

} // namespace

// Camera2D_SetMatrices, overridden: the touch screen's projection widened. Its camera is the
// renderer's one 2D camera, which the top screen's draws pass too (0x2FC258 and 0x2FC300, with
// matrices kept from frame to frame), so the touch screen's own projection is told by its rows,
// x 0 to 320 across, and a copy is widened: the caller's matrix stays as it was (decomp
// docs/file_select.md).
void touchProjection(void *camera, float *projection, const float *view) {
  if (camera == reinterpret_cast<void *>(kTouchCamera2D) && widened() &&
      projection[kClipYScale] == kTouchClipYScale && projection[kClipYOffset] == 1.0F) {
    float widenedProjection[kMatrixFloats];
    for (int i = 0; i < kMatrixFloats; ++i) {
      widenedProjection[i] = projection[i];
    }
    // Clip y of x is the game's of x' = (x + margin) * 320 / 400, so x -40 to 360 spans what
    // 0 to 320 did.
    constexpr float squeeze = kTouchWidth / kTopWidth;
    widenedProjection[kClipYOffset] += widenedProjection[kClipYScale] * kWideMargin * squeeze;
    widenedProjection[kClipYScale] *= squeeze;
    // The single-screen Map tab draws the game's map scaled into its panel: the map's draws
    // are queued with the menus' own in the touch screen's layers, so every layer's projection is
    // scaled, and the menus' frame is placed back by as much (pause_menu.cpp drawMapMenu).
    if (ScreenScale placing; mapTabScale(placing)) {
      constexpr int kRow = 4;
      for (int row = 0; row < kRow; ++row) {
        float *line = widenedProjection + row * kRow;
        line[3] += line[0] * placing.aboutX * (1.0F - placing.across) +
                   line[1] * placing.aboutY * (1.0F - placing.down);
        line[0] *= placing.across;
        line[1] *= placing.down;
      }
    }
    setMatricesGame(camera, widenedProjection, view);
    return;
  }
  setMatricesGame(camera, projection, view);
}

// The One Screen's Presentation_Target, overridden: the game's, binding rows 0 to 400 of the top
// screen for a touch screen it draws there while widened, not 40 to 360.
//
// The single-screen menus are drawn over the top screen rather than in its place
// (menusComposited): no swap, and the touch screen's pass goes over the game's own top screen,
// which dims as the screens open and shows the scene as they close, under the menus fading in and
// out (pause_menu.cpp menuPresence).
void presentationTarget(void *renderer, uint32_t command) {
  const bool composited = menusComposited();
  if (composited) {
    guest::write<uint8_t>(reinterpret_cast<void *>(kTosClosing), 0, 1);
  }
  const Binding outer = binding;
  binding = Binding::Target;
  presentationTargetGame(renderer, command);
  binding = outer;
  if (composited && command == kTargetTop) {
    guest::write<uint32_t>(reinterpret_cast<void *>(kTosForegroundFrame), 0, 1);
  }
}

// The One Screen's Presentation_DrawQueued, overridden: the game's, a file select fade it spreads
// over the top screen's rows drawn through a viewport grown to match touchProjection.
void drawQueued(void *node, void (*draw)(void *node)) {
  const Binding outer = binding;
  binding = Binding::Fade;
  drawQueuedGame(node, draw);
  binding = outer;
}

// glViewport, overridden for The One Screen's two passes above; every other viewport is the game's.
// A fade's quad is spread over the top screen's rows with the touch screen's projection, which
// touchProjection squeezes by 320 / 400, so its viewport grows by 400 / 320 about its middle.
void viewport(int x, int y, int width, int height) {
  if (binding == Binding::Target && y == kTouchFirstRow && height == kTouchRows && widened()) {
    y = 0;
    height = static_cast<int>(kTopWidth);
  } else if (binding == Binding::Fade && y == 0 && height == static_cast<int>(kTopWidth) &&
             widened()) {
    const int grown = static_cast<int>(static_cast<float>(height) * kTopWidth / kTouchWidth);
    y -= (grown - height) / 2;
    height = grown;
  }
  viewportGame(x, y, width, height);
}

// The fade primitive, overridden for two fills of the whole screen; every other call is the game's.
// Gameplay_Draw's fill of the touch screen goes through The One Screen's primitive, as
// TransitionFade_Draw's does, so its top-screen pass fills the whole screen, not rows 40 to 360.
// FUN_0045d018's fill of the top screen: at file select The One Screen draws over that screen but
// lets it show through, and the touch screen's fill already fades the whole of it, so a see-through
// fill is left out. An opaque one is kept: file select can end later in the same tick (the touch
// screen's update, 0x431040), and then The One Screen shows this screen's own pass alone.
void fadePrimitive(void *queue, uint32_t lane, const float *rgba, uint32_t order) {
  const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
  if (caller == kGameplayDraw + kGameplayDrawTouchFillCall + 4) {
    guest::function<FadeFn>(kBaseFadePrimitive)(queue, lane, rgba, order);
    return;
  }
  if (caller == kScreenFill + kScreenFillTopCall + 4 && fileSelectUp() && rgba[3] < 1.0F) {
    return;
  }
  fadePrimitiveGame(queue, lane, rgba, order);
}

// The One Screen's tos_common_backdrop, overridden: the touch screen's backdrop as it draws it,
// over x -40 to 360 instead of 0 to 320 while widened.
void drawBackdrop(void *model, void (*draw)(void *model)) {
  // Over the scene the single-screen menus bring their own backdrop, faded with them.
  if (menusComposited()) {
    return;
  }
  if (!widened()) {
    backdropGame(model, draw);
    return;
  }
  const auto scale = guest::read<float>(model, kScaleX);
  const auto offset = guest::read<float>(model, kOffsetX);
  guest::write(model, kScaleX, scale * kTopWidth / kTouchWidth);
  guest::write(model, kOffsetX, offset - (kTopWidth - kTouchWidth) / 2);
  backdropGame(model, draw);
  guest::write(model, kScaleX, scale);
  guest::write(model, kOffsetX, offset);
}

// FileChoose_InitQuads, overridden (hooks.s file_choose_init_quads): file select's quads as the
// game builds them as it opens, BACK cornered.
void initFileChooseQuads() {
  fileChooseGame();
  const auto batch = guest::read<uintptr_t>(kFileChoose + kFileChooseQuads);
  const QuadTables tables{kFileChoose + kFileChooseQuadPositions, kFileChooseQuadSizes};
  trimCells(batch, tables, {kFileChooseQuadUvs, kFileChooseQuadUvSizes}, kFileChooseQuadCount);
  shiftQuads(batch, tables, {kFileChooseQuadBack, kBackQuads}, kCorneredBack);
  shiftQuads(batch, tables, {kFileChooseQuadBackLit, kBackLitQuads}, kCorneredBack);
}

// Dialog_InitQuads, overridden (hooks.s dialog_init_quads): what is said over a screen ("Save
// completed.") has a BACK of its own, built each time it opens, cornered where the screen under it
// is widened.
void initDialogQuads() {
  dialogGame();
  // The second batch; the first is one quad.
  const auto batch = guest::read<uintptr_t>(kDialogBatches + sizeof(uint32_t));
  const QuadTables tables{kDialogQuadPositions, kDialogQuadSizes};
  trimCells(batch, tables, {kDialogQuadUvs, kDialogQuadUvSizes}, kDialogQuadCount);
  if (!widened()) {
    return;
  }
  shiftQuads(batch, tables, {kDialogQuadBack, kBackQuads}, kCorneredBack);
  shiftQuads(batch, tables, {kDialogQuadBackLit, kBackLitQuads}, kCorneredBack);
}

} // namespace z3dmods::oot3d
