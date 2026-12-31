// The game on one screen. The 3DS draws the top screen, then its touch screen; here the touch
// screen's pass draws the page that is up (file select, the pause screens, a dialog, the ocarina)
// over the finished top picture, and no second picture is made. With no page up the pass goes to
// the touch screen's own buffer as in the game, and nobody sees it.
//
// A page takes the whole picture, whatever its shape (common/view.hpp): its projection spans the
// view, so everything keeps its size and place about the middle, its backdrop covers the view, and
// what is moved past the touch screen's edges shows: BACK, cornered by FileChoose_InitQuads and
// Dialog_InitQuads, overridden here, and by the pause screens (pause_screens.cpp; decomp
// docs/frame.md "The screens", docs/file_select.md, docs/pause.md). The ocarina's page is drawn
// smaller, in a place of its own (ocarina_touch.hpp).
#include "one_screen.hpp"

#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "game.hpp"
#include "menu_quads.hpp"
#include "ocarina_touch.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Camera2D_SetMatrices, from hooks.s.
void setMatricesGame(void *camera, float *projection, const float *view);

// The rest of the game's that is overridden here, from hooks.s.
void fileChooseGame();
void dialogGame();
void bindTargetGame(void *renderer, uint32_t target);
void transferTargetGame(void *renderer, uint32_t target);
void fillBlackGame(void *renderer);
void touchLayerGame();
// The angle is a float in a VFP register, the game's convention; the patch is built softfp.
__attribute__((pcs("aapcs-vfp"))) void *queueFillGame(void *queue, uint32_t lane, const float *rgba,
                                                      const float *rect, uint32_t order,
                                                      float angle);
void fadePrimitiveGame(void *queue, uint32_t lane, const float *rgba, uint32_t order);
void queueSpriteGame(void *owner, void *sprite, void *texture, const float *rgba);

namespace {

// File select's and a dialog's BACK's two quads and BACK lit's three.
inline constexpr uint32_t kBackQuads = 2;
inline constexpr uint32_t kBackLitQuads = 3;

// The projection's row for clip y, of a 4x4 row-major matrix; x is the touch screen's across, and
// the row before it, clip x, is of its down.
inline constexpr int kRow = 4;
inline constexpr int kClipYScale = 4;
inline constexpr int kClipYOffset = 7;
inline constexpr int kMatrixFloats = 16;
// The touch screen's projection's clip y scale: clip y = 1 - x / 160.
inline constexpr float kTouchClipYScale = -2.0F / kTouchWidth;
// A model's transform's scales and offsets, across and down.
inline constexpr uint32_t kScaleX = kMenuBackdropTransform;
inline constexpr uint32_t kOffsetX = kMenuBackdropTransform + 3 * sizeof(float);
inline constexpr uint32_t kScaleY = kMenuBackdropTransform + 5 * sizeof(float);
inline constexpr uint32_t kOffsetY = kMenuBackdropTransform + 7 * sizeof(float);

// A fill's rect: its top, bottom, left and right.
inline constexpr int kFillTop = 0;
inline constexpr int kFillBottom = 1;
inline constexpr int kFillLeft = 2;
inline constexpr int kFillRight = 3;
inline constexpr int kFillEdges = 4;
// How much of the menus' dimming the scene behind the room gets.
inline constexpr float kRoomDim = 0.4F;

using ViewportFn = void (*)(int x, int y, int width, int height);
using MovieDrawFn = void (*)(void *movie);

int32_t gameMode() {
  return guest::read<int32_t>(kSaveContext + kSaveGameMode);
}

bool fileSelectUp() {
  return (gameMode() == kGameModeFileSelect || gameMode() == kGameModeTitle) &&
         guest::read<uint32_t>(kFileChoose + kFileChooseActive) != 0;
}

bool modeSelectUp() {
  const auto screen = guest::read<uintptr_t>(kModeSelect);
  return gameMode() == kGameModeTitle && screen != 0 &&
         guest::read<uint8_t>(screen + kModeSelectDrawn) != 0;
}

bool pauseUp() {
  return guest::read<int32_t>(kItemMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kGearMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kSaveMenuState) != kMenuScreenClosed;
}

// The boss gallery's Quit in the view's corner, as every page's BACK: its sprites from wherever the
// game has set them, on the touch screen, or from a former view's corner.
void cornerBossQuit() {
  // A sprite is this near the touch screen's side while the game has it there, up or pressed.
  constexpr float kNear = 8.0F;
  constexpr uint32_t kPlaces[] = {kScreenSpriteAnimated, kScreenSpritePlace};
  static constinit Shift placed;
  const Shift shift = backShift();
  for (uint32_t index = kBossQuitSprite; index < kBossQuitSprite + kBossQuitSprites; ++index) {
    const auto sprite =
        guest::read<uintptr_t>(kScreenSprites + kScreenSpritesTouch + index * sizeof(uint32_t));
    if (sprite == 0) {
      continue;
    }
    for (const uint32_t place : kPlaces) {
      const auto x = guest::read<float>(sprite + place);
      const auto y = guest::read<float>(sprite + place + sizeof(float));
      const Shift from = x >= 0.0F && x < kNear ? Shift{} : placed;
      guest::write(sprite + place, x - from.x + shift.x);
      guest::write(sprite + place + sizeof(float), y - from.y + shift.y);
    }
  }
  placed = shift;
}

// What the touch screen's pass has to show.
struct Page {
  enum class Kind : uint8_t { None, Whole, Ocarina };
  Kind kind = Kind::None;
  // Drawn on the top picture as it is, without the touch screen's backdrop between them.
  bool overPicture = false;
};

Page pageUp() {
  if (pauseUp()) {
    return {Page::Kind::Whole, menusComposited()};
  }
  if (guest::read<int32_t>(kDialogState) != 0 || fileSelectUp() || modeSelectUp()) {
    return {Page::Kind::Whole, true};
  }
  if (gameMode() == kGameModeBossGallery) {
    return {Page::Kind::Whole, false};
  }
  if (guest::read<int32_t>(kOcarinaScreenState) != kOcarinaScreenClosed) {
    return {Page::Kind::Ocarina, true};
  }
  return {};
}

// The touch screen's pass, from its target's binding to its transfer.
class TouchPass {
public:
  void bind(void *renderer) {
    renderer_ = renderer;
    page_ = pageUp();
    if (page_.kind == Page::Kind::None) {
      bindTargetGame(renderer, kRendererTargetTouch);
      return;
    }
    bindPicture();
    if (gameMode() == kGameModeBossGallery) {
      cornerBossQuit();
    }
    if (page_.kind == Page::Kind::Ocarina) {
      place(ocarinaPlace());
    }
  }

  // From inside the pass, a whole page with nothing behind it.
  void showWhole() {
    page_ = {Page::Kind::Whole, false};
    bindPicture();
    fillBlackGame(renderer_);
  }

  void end() {
    page_ = {};
    renderer_ = nullptr;
  }

  [[nodiscard]] bool on() const {
    return renderer_ != nullptr;
  }
  [[nodiscard]] const Page &page() const {
    return page_;
  }

private:
  void bindPicture() const {
    bindTargetGame(renderer_, kRendererTargetTop);
    guest::write<uint32_t>(renderer_, kRendererTarget, kRendererTargetTouch);
  }

  // The picture lies on its side in its buffer: a row is a column of the screen from the right, and
  // each holds the screen's height from the bottom, at twice the pixels. The buffer holds the whole
  // view, and `page` is in the canvas's pixels.
  static void place(const PagePlace &page) {
    const View &shown = view();
    const float width = kTouchWidth * page.scale * shown.squeezeX();
    const float height = kTouchHeight * page.scale * shown.squeezeY();
    const float left = (page.left + shown.marginX()) * shown.squeezeX();
    const float top = (page.top + shown.marginY()) * shown.squeezeY();
    constexpr float kAcross = 2.0F;
    guest::function<ViewportFn>(kGlViewport)(
        static_cast<int>((kTouchHeight - top - height) * kAcross),
        static_cast<int>(kTopWidth - left - width), static_cast<int>(height * kAcross),
        static_cast<int>(width));
  }

  void *renderer_ = nullptr;
  Page page_;
};

constinit TouchPass touchPass;

constinit CorneredBack fileChooseBack;
constinit CorneredBack dialogBack;

// The view past the touch screen at each side.
float sideMargin() {
  return kWideMargin + view().marginX();
}

// Scales a model's transform by `scale` about `middle` of the axis whose fields these are, and
// puts it back.
class ScaledAxis {
public:
  ScaledAxis(uintptr_t model, uint32_t scaleField, uint32_t offsetField, float scale, float middle)
      : scaleAt_(model + scaleField), offsetAt_(model + offsetField),
        scale_(guest::read<float>(scaleAt_)), offset_(guest::read<float>(offsetAt_)) {
    guest::write(scaleAt_, scale_ * scale);
    guest::write(offsetAt_, middle + (offset_ - middle) * scale);
  }
  ~ScaledAxis() {
    guest::write(scaleAt_, scale_);
    guest::write(offsetAt_, offset_);
  }
  ScaledAxis(const ScaledAxis &) = delete;
  ScaledAxis &operator=(const ScaledAxis &) = delete;
  ScaledAxis(ScaledAxis &&) = delete;
  ScaledAxis &operator=(ScaledAxis &&) = delete;

private:
  uintptr_t scaleAt_;
  uintptr_t offsetAt_;
  float scale_;
  float offset_;
};

} // namespace

bool wholePageUp() {
  return touchPass.page().kind == Page::Kind::Whole || pageUp().kind == Page::Kind::Whole;
}

// Camera2D_SetMatrices, overridden: the touch screen's projection widened. Its camera is the
// renderer's one 2D camera, which the top screen's draws pass too (0x2FC258 and 0x2FC300, with
// matrices kept from frame to frame), so the touch screen's own projection is told by its rows,
// x 0 to 320 across, and a copy is widened: the caller's matrix stays as it was (decomp
// docs/file_select.md).
void touchProjection(void *camera, float *projection, const float *position) {
  if (camera == reinterpret_cast<void *>(kTouchCamera2D) && wholePageUp() &&
      projection[kClipYScale] == kTouchClipYScale && projection[kClipYOffset] == 1.0F) {
    float widenedProjection[kMatrixFloats];
    for (int i = 0; i < kMatrixFloats; ++i) {
      widenedProjection[i] = projection[i];
    }
    // The touch screen's middle, clip 0 both ways, stays; the view spans what the screen did.
    for (int i = 0; i < kRow; ++i) {
      widenedProjection[i] *= view().squeezeY();
      widenedProjection[kClipYScale + i] *= kTouchWidth / view().width;
    }
    // The single-screen Map tab draws the game's map scaled into its panel: the map's draws
    // are queued with the menus' own in the touch screen's layers, so every layer's projection is
    // scaled, and the menus' frame is placed back by as much (pause_menu.cpp drawMapMenu).
    if (ScreenScale placing; mapTabScale(placing)) {
      for (int row = 0; row < kRow; ++row) {
        float *line = widenedProjection + row * kRow;
        line[3] += line[0] * placing.aboutX * (1.0F - placing.across) +
                   line[1] * placing.aboutY * (1.0F - placing.down);
        line[0] *= placing.across;
        line[1] *= placing.down;
      }
    }
    if (roomUp()) {
      roomProjection(widenedProjection);
    }
    setMatricesGame(camera, widenedProjection, position);
    return;
  }
  setMatricesGame(camera, projection, position);
}

// Renderer_BindTarget, overridden: the touch screen's pass goes on the top screen's buffer while it
// has a page to show. In 3D the game keeps its two screens: the one buffer holds one eye at a time.
void bindTarget(void *renderer, uint32_t target) {
  if (target == kRendererTargetTouch && guest::read<uint8_t>(renderer, kRendererReady) != 0 &&
      guest::read<uint8_t>(renderer, kRendererStereo) == 0) {
    touchPass.bind(renderer);
    return;
  }
  bindTargetGame(renderer, target);
}

// Renderer_TransferTarget, overridden: the picture is done once the touch screen's pass is, and the
// touch screen's own buffer goes nowhere.
void transferTarget(void *renderer, uint32_t target) {
  if (guest::read<uint8_t>(renderer, kRendererStereo) != 0) {
    transferTargetGame(renderer, target);
  } else if (target == kRendererTargetTouch) {
    transferTargetGame(renderer, kRendererTargetTop);
    touchPass.end();
  }
  if (target == kRendererTargetTouch) {
    nextPicture();
  }
}

// Renderer_FillBlack, overridden: not over the picture a page is drawn on.
void fillBlack(void *renderer) {
  if (!touchPass.on() || !touchPass.page().overPicture) {
    fillBlackGame(renderer);
  }
}

// TouchScreen2D_BeginLayer0, overridden: the backdrop left out where the picture shows, or covering
// the view about its middle: at 5:3 spread over x -40 to 360 instead of 0 to 320.
void drawTouchLayer() {
  const Page &page = touchPass.page();
  if (page.kind != Page::Kind::Whole || page.overPicture) {
    const auto hidden = guest::read<int32_t>(kTouchPoint + kTouchBackdropHidden);
    guest::write<int32_t>(kTouchPoint + kTouchBackdropHidden, 1);
    touchLayerGame();
    guest::write<int32_t>(kTouchPoint + kTouchBackdropHidden, hidden);
    return;
  }
  const auto backdrop = guest::read<uintptr_t>(kTouchPoint + kTouchBackdrop);
  if (backdrop == 0) {
    touchLayerGame();
    return;
  }
  const float cover = view().cover();
  const ScaledAxis across(backdrop, kScaleX, kOffsetX, cover * kTopWidth / kTouchWidth,
                          kTouchWidth / 2.0F);
  const ScaledAxis down(backdrop, kScaleY, kOffsetY, cover, kTouchHeight / 2.0F);
  touchLayerGame();
}

// Hud_Draw, overridden: the touch screen's HUD, which the app draws its own of (hud.toml).
void drawHud() {
}

// ScreenFill_Queue, overridden. The top screen's fills, whole or a cutscene's two bars, are spread
// over the view with the picture they lie on. The touch screen's reach on from its edges over a
// whole page's picture, and with no such page up there is nothing of theirs to fill.
__attribute__((pcs("aapcs-vfp"))) void *queueFill(void *queue, uint32_t lane, const float *rgba,
                                                  const float *rect, uint32_t order, float angle) {
  const View &shown = view();
  if (lane < kScreenFillTouchLane) {
    const auto spread = [](float at, float side, float squeeze) {
      return side / 2.0F + (at - side / 2.0F) / squeeze;
    };
    const float filled[] = {spread(rect[kFillTop], kCanvasHeight, shown.squeezeY()),
                            spread(rect[kFillBottom], kCanvasHeight, shown.squeezeY()),
                            spread(rect[kFillLeft], kCanvasWidth, shown.squeezeX()),
                            spread(rect[kFillRight], kCanvasWidth, shown.squeezeX())};
    // The scene shows through the room's openings: dimmed less than behind the game's menus.
    const float lighter[] = {rgba[0], rgba[1], rgba[2], rgba[3] * (roomUp() ? kRoomDim : 1.0F)};
    return queueFillGame(queue, lane, lighter, filled, order, angle);
  }
  if (!wholePageUp()) {
    return nullptr;
  }
  float filled[kFillEdges];
  for (int edge = 0; edge < kFillEdges; ++edge) {
    filled[edge] = rect[edge];
  }
  filled[kFillTop] -= filled[kFillTop] <= 0.0F ? shown.marginY() : 0.0F;
  filled[kFillBottom] += filled[kFillBottom] >= kTouchHeight ? shown.marginY() : 0.0F;
  filled[kFillLeft] -= filled[kFillLeft] <= 0.0F ? sideMargin() : 0.0F;
  filled[kFillRight] += filled[kFillRight] >= kTouchWidth ? sideMargin() : 0.0F;
  return queueFillGame(queue, lane, rgba, filled, order, angle);
}

// The fade primitive, overridden for FUN_0045d018's fill of the top screen: file select shows that
// screen under it, and the touch screen's fill already fades the whole picture, so a see-through
// fill is left out. An opaque one is kept: file select can end later in the same tick (the touch
// screen's update, 0x431040), and then the top screen's own pass shows alone.
void fadePrimitive(void *queue, uint32_t lane, const float *rgba, uint32_t order) {
  const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
  if (caller == kScreenFill + kScreenFillTopCall + 4 && fileSelectUp() && rgba[3] < 1.0F) {
    return;
  }
  fadePrimitiveGame(queue, lane, rgba, order);
}

// ModeSelect_QueueSprite, overridden: the title's choice of quest without its background, over the
// title. PRESS START, which had a screen to itself, goes from the picture's middle to between the
// logo's last line and the copyright's, small enough to clear both and the sword's point.
void queueModeSelectSprite(void *owner, void *sprite, void *texture, const float *rgba) {
  constexpr float kPromptDown = 64.0F;
  constexpr float kPromptScale = 0.7F;
  if (sprite == static_cast<uint8_t *>(owner) + kModeSelectBackground) {
    return;
  }
  if (sprite != static_cast<uint8_t *>(owner) + kModeSelectPrompt ||
      guest::read<uint8_t>(owner, kModeSelectChoosing) == 1) {
    queueSpriteGame(owner, sprite, texture, rgba);
    return;
  }
  // It shrinks towards its pivot, so its middle is brought back.
  const auto shrunk = [sprite](uint32_t size, uint32_t pivot) {
    return (guest::read<float>(sprite, size) / 2.0F - guest::read<float>(sprite, pivot)) *
           (1.0F - kPromptScale);
  };
  const auto x = guest::read<float>(sprite, kModeSelectSpriteX);
  const auto y = guest::read<float>(sprite, kModeSelectSpriteY);
  const auto scale = guest::read<float>(sprite, kModeSelectSpriteScale);
  guest::write<float>(sprite, kModeSelectSpriteX,
                      x + shrunk(kModeSelectSpriteWidth, kModeSelectSpritePivotX));
  guest::write<float>(sprite, kModeSelectSpriteY,
                      y + shrunk(kModeSelectSpriteHeight, kModeSelectSpritePivotY) + kPromptDown);
  guest::write<float>(sprite, kModeSelectSpriteScale, scale * kPromptScale);
  queueSpriteGame(owner, sprite, texture, rgba);
  guest::write<float>(sprite, kModeSelectSpriteX, x);
  guest::write<float>(sprite, kModeSelectSpriteY, y);
  guest::write<float>(sprite, kModeSelectSpriteScale, scale);
}

// MovieScreen_DrawTouch, overridden: the list of films takes the whole picture; a film is the top
// screen's alone.
void drawMovieTouch(void *movie) {
  const auto state = guest::read<uint32_t>(movie, kMovieScreenState);
  if (state <= kMovieScreenSelecting && touchPass.on()) {
    touchPass.showWhole();
  }
  guest::read<MovieDrawFn>(kMovieScreenTouchDraws + state * sizeof(uint32_t))(movie);
}

// FileChoose_InitQuads, overridden (hooks.s file_choose_init_quads): file select's quads as the
// game builds them as it opens, BACK cornered.
void initFileChooseQuads() {
  fileChooseGame();
  const auto batch = guest::read<uintptr_t>(kFileChoose + kFileChooseQuads);
  const QuadTables tables{kFileChoose + kFileChooseQuadPositions, kFileChooseQuadSizes};
  trimCells(batch, tables, {kFileChooseQuadUvs, kFileChooseQuadUvSizes}, kFileChooseQuadCount);
  fileChooseBack.build(
      batch, tables, {{kFileChooseQuadBack, kBackQuads}, {kFileChooseQuadBackLit, kBackLitQuads}});
}

void followFileChooseBack() {
  fileChooseBack.follow(guest::read<uintptr_t>(kFileChoose + kFileChooseQuads));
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
  if (!wholePageUp()) {
    dialogBack = {};
    return;
  }
  dialogBack.build(batch, tables,
                   {{kDialogQuadBack, kBackQuads}, {kDialogQuadBackLit, kBackLitQuads}});
}

void followDialogBack() {
  dialogBack.follow(guest::read<uintptr_t>(kDialogBatches + sizeof(uint32_t)));
}

} // namespace z3dmods::oot3d
