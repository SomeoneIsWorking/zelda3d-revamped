// The title's and file select's touch screens on the top screen, as OoT3D's file select shows its
// touch screen there: their draws queue the game's own layouts on the top screen at full size, in
// its middle. File select's list takes the place of the top screen's title bar (layout_draws.cpp
// skips it) over its background; Return in the corner and the Start page (file_start_page.cpp,
// which also keeps what the game parks past the touch screen's edge out of sight) take the whole
// width. The game hit-tests touches where it draws, so the
// stylus's 320 columns span the top screen's 400 while these screens are up (decomp docs/ui.md
// "Title and file select").
#include "top_touch_screen.hpp"

#include "../common/guest.hpp"
#include "choice_menu.hpp"
#include "file_start_page.hpp"
#include "pause_menu.hpp"
#include "notebook_screen.hpp"
#include "layout_draws.hpp"
#include "menu_room.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's TouchPanelReader_ReadLatest, from hooks.s.
bool readTouchGame(void *reader, void *status);
// The game's LayoutDrawManager_DrawQueue, from hooks.s.
void drawQueueGame(void *manager, int32_t queue, void *context);
namespace {

using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);

// The touch screens the patch has the game draw on the top screen.
inline constexpr uintptr_t kScreensOnTop[] = {
    kTitleUiScreen,       kFileSelectUiScreen,  kItemsUiScreen,        kMasksUiScreen,
    kGearUiScreen,        kMapUiScreen,         kScheduleUiScreen,     kOcarinaUiScreen,
    kPresentItemUiScreen, kPresentMaskUiScreen, kPresentPhotoUiScreen, kLapTimeUiScreen};

// PRESS START, under the title's logo.
inline constexpr float kPressStartDrop = 44.0F;

struct Placement {
  float x;
  float y;
  float scale;
};

// The touch screen's frame in the middle of the top screen.
inline constexpr Placement kCentred{kTouchLeft, 0.0F, 1.0F};
inline constexpr Placement kPressStart{kCentred.x, kPressStartDrop, 1.0F};

bool onTop(uintptr_t screen) {
  for (const uintptr_t each : kScreensOnTop) {
    if (each == screen) {
      return true;
    }
  }
  return false;
}

void place(void *layout, const Placement &at) {
  ui::place(ui::root(layout), at.x, at.y, at.scale);
}

void queueLayout(void *manager, void *layout, int32_t queue, int32_t order) {
  guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(manager, layout, queue, order);
}

// A register of the PICA's written among the game's commands.
void writePica(uint32_t reg, uint32_t value) {
  auto **next = reinterpret_cast<uint32_t **>(kPicaCommandNext);
  uint32_t *at = *next;
  if (at >= guest::read<uint32_t *>(kPicaCommandEnd)) {
    return;
  }
  at[0] = value;
  at[1] = kPicaCommandAllBytes | reg;
  *next = at + 2;
}

// The top screen's target has its x up the screen at two per line and its y leftwards across it.
struct TargetRect {
  uint32_t fromX;
  uint32_t toX;
  uint32_t fromY;
  uint32_t toY;
};

// The first target pixel whose centre is at or past an edge.
uint32_t targetPixel(float edge) {
  return static_cast<uint32_t>(edge + 0.5F);
}

TargetRect onTarget(const TopRect &rect) {
  const float lines = static_cast<float>(kTopTargetWidth) / kTopHeight;
  return {targetPixel(lines * (kTopHeight - rect.bottom)),
          targetPixel(lines * (kTopHeight - rect.top)), targetPixel(kTopWidth - rect.right),
          targetPixel(kTopWidth - rect.left)};
}

// Queue 1 drawn once for each rect armed since it was last drawn, clipped to it as a PICA scissor
// in the top screen's target, whose x runs up the screen at two per line and y leftwards across it;
// the pass's own scissor, the whole target, is put back after.
class QueueClip {
public:
  void arm(const TopRect &rect) {
    if (count_ < kRects) {
      rects_[count_++] = rect;
    }
  }

  void drawQueue(void *manager, int32_t queue, void *context) {
    const uint32_t count = count_;
    count_ = 0;
    if (count == 0) {
      drawQueueGame(manager, queue, context);
      return;
    }
    for (uint32_t i = 0; i < count; ++i) {
      const TargetRect rect = onTarget(rects_[i]);
      scissor(rect.fromX | rect.fromY << 16U, (rect.toX - 1) | (rect.toY - 1) << 16U);
      drawQueueGame(manager, queue, context);
    }
    scissor(0, (kTopTargetWidth - 1) | (kTopTargetHeight - 1) << 16U);
  }

private:
  static constexpr uint32_t kRects = 2;

  static void scissor(uint32_t from, uint32_t to) {
    writePica(kPicaRegScissorFrom, from);
    writePica(kPicaRegScissorTo, to);
    writePica(kPicaRegScissorMode, kPicaScissorInside);
  }

  TopRect rects_[kRects] = {};
  uint32_t count_ = 0;
};

constinit QueueClip queueClip;

// The Map screen's map drawn into a rect of the top screen, and nowhere with an empty one. The game
// draws its models among the scene's and through the map's own camera, so with a map the scene goes
// into the rect too; with none ("No Map") only the quads over the scene do, its dark. The layouts'
// queues in between keep the whole screen.
class MapInset {
public:
  void arm(const TopRect &rect) {
    rect_ = rect;
    armed_ = true;
    mapped_ = false;
  }

  void setMapped(bool mapped) {
    mapped_ = mapped;
  }

  void afterScene() {
    if (armed_) {
      viewport(onTarget(rect_));
    }
  }

  void beforeQueue(int32_t queue) {
    if (armed_ && queue > kDrawQueueTopBack && queue <= kDrawQueueTop3) {
      viewport(kWhole);
    }
  }

  void afterQueue(int32_t queue) {
    if (armed_ && queue < kDrawQueueTop3 && (mapped_ || queue > kDrawQueueTopBack)) {
      viewport(onTarget(rect_));
    }
    armed_ = armed_ && queue != kDrawQueueTop3;
  }

private:
  static constexpr TargetRect kWhole = {0, kTopTargetWidth, 0, kTopTargetHeight};
  static void viewport(const TargetRect &rect) {
    const float halfWidth = static_cast<float>(rect.toX - rect.fromX) / 2.0F;
    const float halfHeight = static_cast<float>(rect.toY - rect.fromY) / 2.0F;
    writePica(kPicaRegViewportHalfWidth, shortFloat(halfWidth));
    writePica(kPicaRegViewportHalfHeight, shortFloat(halfHeight));
    writePica(kPicaRegViewportWidthInverse, halfWidth > 0.0F ? longFloat(1.0F / halfWidth) : 0);
    writePica(kPicaRegViewportHeightInverse, halfHeight > 0.0F ? longFloat(1.0F / halfHeight) : 0);
    writePica(kPicaRegViewportFrom, rect.fromX | rect.fromY << 16U);
  }

  // The PICA's floats, their exponent of 7 bits, of a positive number.
  static constexpr uint32_t kMantissaBits = 23;
  static constexpr uint32_t kExponentShift = 127 - 63;

  static uint32_t rebased(float value) {
    return __builtin_bit_cast(uint32_t, value) - (kExponentShift << kMantissaBits);
  }

  static uint32_t shortFloat(float value) {
    constexpr uint32_t kShortMantissaBits = 16;
    return value > 0.0F ? rebased(value) >> (kMantissaBits - kShortMantissaBits) : 0;
  }

  static uint32_t longFloat(float value) {
    return rebased(value) << 1U;
  }

  TopRect rect_ = {};
  bool armed_ = false;
  bool mapped_ = false;
};

constinit MapInset mapInset;

} // namespace

// TitleScreen_Draw's tail call queueing PRESS START (layout_draws.cpp). The screen draws before its
// first update has worked its matrices out, with every part at the screen's origin, so the layout
// is drawn once an update has put it in its place.
void drawTitlePressStart(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  place(layout, kPressStart);
  if (ui::drawnX(ui::root(layout)) != kPressStart.x) {
    return;
  }
  queueLayout(manager, layout, kDrawQueueTop3, order);
}

// FileSelectScreen_Draw's queueing of the list, over the whole top screen: its black fades that
// too.
void drawFileList(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  place(layout, kCentred);
  queueLayout(manager, layout, kDrawQueueTop1, order);
  placeFileStartRow(reinterpret_cast<void *>(kFileSelectUiScreen));
}

// FileSelectScreen_Draw's tail call queueing its prompts, over everything; the black that dims
// the touch screen behind them spans the top screen.
void drawFileDialogs(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  place(layout, kCentred);
  auto *black = guest::read<uint8_t *>(layout, kUiDialogBlackScreen);
  ui::place(black, -kCentred.x, 0.0F, 1.0F);
  ui::set(black, kUiWidgetScale, kTopWidth / kTouchWidth, kUiWidgetScaleX, 1.0F);
  queueLayout(manager, layout, kDrawQueueTop3, order);
}

bool touchesTop() {
  return onTop(guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen));
}

// TouchPanelReader_ReadLatest, overridden (Input_ReadTouch's read of the stylus): across the top
// screen while a touch screen the patch has the game draw there is up, as the app maps the pointer
// over it (screens.toml touch_menus).
bool readTouch(void *reader, void *status) {
  const bool read = readTouchGame(reader, status);
  const auto active = guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen);
  if (onTop(active)) {
    const auto x = guest::read<uint16_t>(status, kTouchStatusX);
    guest::write(status, kTouchStatusX,
                 static_cast<uint16_t>(static_cast<float>(x) * kTopWidth / kTouchWidth + 0.5F));
  }
  if (active == kLapTimeUiScreen) {
    readLapTimeTouch(status);
  }
  if (active == kOcarinaUiScreen) {
    // Its page is not drawn: the app's own screen takes what is pressed there.
    guest::write<uint8_t>(status, kTouchStatusTouched, 0);
  }
  if (!readMenuTouch(status)) {
    readNotebookTouch(status);
  }
  return read;
}

void clipTopQueue1(const TopRect &rect) {
  queueClip.arm(rect);
}

void insetTopMap(const TopRect &rect) {
  mapInset.arm(rect);
}

// LayoutDrawManager_DrawQueue overridden: queue 1 is drawn by Graph_DrawTopScreen alone, clipped to
// the rects armed since; every other queue is the game's, its layouts on the walls they stand on.
void drawQueue(void *manager, int32_t queue, void *context) {
  startWallQueue();
  mapInset.beforeQueue(queue);
  if (queue == kDrawQueueTop1) {
    queueClip.drawQueue(manager, queue, context);
  } else {
    drawQueueGame(manager, queue, context);
  }
  mapInset.afterQueue(queue);
}

// QuadDrawManager_DrawQueue2 overridden: Graph_DrawTopScreen's quads right after the scene.
void drawQuadsOverScene(void *manager) {
  constexpr int32_t kQueue = 2;
  mapInset.afterScene();
  guest::function<void (*)(void *, int32_t)>(kQuadDrawManagerDrawQueue)(manager, kQueue);
}

uint32_t sceneModelCount() {
  const auto *models = guest::read<const uint8_t *>(kModelDrawManager + kModelDrawManagerScene);
  return guest::read<uint32_t>(models, kModelListCount);
}

void setTopMapped(bool mapped) {
  mapInset.setMapped(mapped);
}

} // namespace z3dmods::mm3d
