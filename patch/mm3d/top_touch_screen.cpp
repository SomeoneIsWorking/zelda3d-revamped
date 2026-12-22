// The title's and file select's touch screens on the top screen, as OoT3D's file select shows its
// touch screen there: their draws queue the game's own layouts on the top screen at full size, in
// its middle. File select's list takes the place of the top screen's title bar (layout_draws.cpp
// skips it) over its background, clipped to the touch screen's right edge as that edge
// clipped it, so what the game parks past it stays hidden; Return in the corner and the Start page
// (file_start_page.cpp) take the whole width. The game hit-tests touches where it draws, so the
// stylus's 320 columns span the top screen's 400 while these screens are up (decomp docs/ui.md
// "Title and file select").
#include "top_touch_screen.hpp"

#include "../common/guest.hpp"
#include "file_start_page.hpp"
#include "pause_menu.hpp"
#include "notebook_screen.hpp"
#include "layout_draws.hpp"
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
    kTitleUiScreen, kFileSelectUiScreen, kItemsUiScreen,    kMasksUiScreen,
    kGearUiScreen,  kMapUiScreen,        kScheduleUiScreen, kOcarinaUiScreen};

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
    const float lines = static_cast<float>(kTopTargetWidth) / kTopHeight;
    for (uint32_t i = 0; i < count; ++i) {
      const TopRect &rect = rects_[i];
      const uint32_t fromX = pixel(lines * (kTopHeight - rect.bottom));
      const uint32_t toX = pixel(lines * (kTopHeight - rect.top)) - 1;
      const uint32_t fromY = pixel(kTopWidth - rect.right);
      const uint32_t toY = pixel(kTopWidth - rect.left) - 1;
      scissor(fromX | fromY << 16U, toX | toY << 16U);
      drawQueueGame(manager, queue, context);
    }
    scissor(0, (kTopTargetWidth - 1) | (kTopTargetHeight - 1) << 16U);
  }

private:
  static constexpr uint32_t kRects = 2;

  // The first target pixel whose centre is at or past an edge.
  static uint32_t pixel(float edge) {
    return static_cast<uint32_t>(edge + 0.5F);
  }

  static void scissor(uint32_t from, uint32_t to) {
    write(kPicaRegScissorFrom, from);
    write(kPicaRegScissorTo, to);
    write(kPicaRegScissorMode, kPicaScissorInside);
  }

  static void write(uint32_t reg, uint32_t value) {
    auto **next = reinterpret_cast<uint32_t **>(kPicaCommandNext);
    uint32_t *at = *next;
    if (at >= guest::read<uint32_t *>(kPicaCommandEnd)) {
      return;
    }
    at[0] = value;
    at[1] = kPicaCommandAllBytes | reg;
    *next = at + 2;
  }

  TopRect rects_[kRects] = {};
  uint32_t count_ = 0;
};

constinit QueueClip queueClip;

// The list's rect: left of the touch screen's right edge.
inline constexpr TopRect kFilesRect{0.0F, 0.0F, kCentred.x + kTouchWidth, kTopHeight};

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

// FileSelectScreen_Draw's queueing of the list, in a top queue of its own so it can be clipped
// while the Start page is not up.
void drawFileList(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  place(layout, kCentred);
  queueLayout(manager, layout, kDrawQueueTop1, order);
  if (!fileStartPageShown(reinterpret_cast<void *>(kFileSelectUiScreen))) {
    queueClip.arm(kFilesRect);
  }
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
  if (!readMenuTouch(status)) {
    readNotebookTouch(status);
  }
  return read;
}

void clipTopQueue1(const TopRect &rect) {
  queueClip.arm(rect);
}

// LayoutDrawManager_DrawQueue overridden: queue 1 is drawn by Graph_DrawTopScreen alone, clipped to
// the rects armed since; every other queue is the game's.
void drawQueue(void *manager, int32_t queue, void *context) {
  if (queue != kDrawQueueTop1) {
    drawQueueGame(manager, queue, context);
    return;
  }
  queueClip.drawQueue(manager, queue, context);
}

} // namespace z3dmods::mm3d
