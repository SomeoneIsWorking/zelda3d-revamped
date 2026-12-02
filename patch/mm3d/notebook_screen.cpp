// The Bombers' Notebook on the top screen (decomp docs/ui.md "Bombers' Notebook"): its draw, in
// place of the game's, queues the top screen's list and the touch screen's page side by side under
// the title bar, at the scale that fits both across, and leaves out the touch backdrop. The game
// hit-tests the page where it draws it, so the stylus spreads across the top screen
// (top_touch_screen.cpp readTouch).
#include "../common/guest.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"
#include "touch_page.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);
using GetFn = void *(*)();
using FillFn = void (*)(void *fills, int32_t lane, const float *rgba, int32_t order);
using MemberFn = void (*)(void *self, void *context);

inline constexpr float kTitleBarHeight = 30.0F;
inline constexpr float kScale = kTopWidth / (kTopWidth + kTouchWidth);
inline constexpr float kTop =
    kTitleBarHeight + (kTopHeight - kTitleBarHeight - kScale * kTopHeight) / 2.0F;

// Both on queue 1, drawn once clipped to each, as its screen's edges clipped it and the title bar
// covered the list's top.
inline constexpr PageFrame kList{0.0F, kTop, kScale};
inline constexpr PageFrame kPage{kScale * kTopWidth, kTop, kScale};
inline constexpr TopRect kListRect{kList.x(0.0F), kList.y(kTitleBarHeight), kList.x(kTopWidth),
                                   kList.y(kTopHeight)};
inline constexpr TopRect kPageRect{kPage.x(0.0F), kPage.y(0.0F), kPage.x(kTouchWidth),
                                   kPage.y(kTopHeight)};

class Notebook {
public:
  void draw(uint8_t *screen, void *context) {
    const auto owner = guest::read<uintptr_t>(context, kScheduleGateOwner);
    const auto object = guest::read<uintptr_t>(owner + kScheduleGateObject);
    if (object == 0 || guest::read<uint8_t>(object + kScheduleGateMode) != kScheduleGateValue) {
      return;
    }
    manager_ = guest::function<GetFn>(kLayoutDrawManagerGet)();
    queue(layout(screen, kScheduleTopBackground), 0, kDrawQueueTopBack);
    runMember(screen, kScheduleDrawTop, context);
    runMember(screen, kScheduleDrawTouch, context);
    clipTopQueue1(kListRect);
    clipTopQueue1(kPageRect);
    queue(layout(screen, kScheduleTitleBar), 0);
    if (guest::read<int32_t>(screen, kSchedulePrompt) != kSchedulePromptNone ||
        guest::read<uint8_t>(guest::read<uintptr_t>(screen, kSchedulePromptState) +
                             kSchedulePromptClosing) != 0) {
      queue(layout(screen, kSchedulePromptLayout), 1);
    }
  }

private:
  static void *layout(const uint8_t *screen, uint32_t field) {
    return guest::read<void *>(screen, field);
  }

  void queue(void *layout, int32_t order, int32_t queue = kDrawQueueTop2) const {
    if (layout != nullptr) {
      guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(manager_, layout, queue, order);
    }
  }

  void queueIn(void *layout, const PageFrame &frame, int32_t order) {
    if (layout != nullptr) {
      roots_.place(layout, frame);
      queue(layout, order, kDrawQueueTop1);
    }
  }

  // A pointer to member function: its function, then the object's adjustment times two, odd when
  // the function is a vtable offset.
  void runMember(uint8_t *screen, uint32_t field, void *context) {
    auto function = guest::read<uintptr_t>(screen, field);
    const auto adjust = guest::read<int32_t>(screen, field + sizeof(uint32_t));
    if (function == 0 && (adjust & 1) == 0) {
      return;
    }
    uint8_t *self = screen + (adjust >> 1);
    if ((adjust & 1) != 0) {
      function = guest::read<uintptr_t>(guest::read<uintptr_t>(self, 0) + function);
    }
    switch (function) {
    case kScheduleScreenDrawList:
      drawList(self);
      break;
    case kScheduleScreenDrawTopA:
      drawTopA(self);
      break;
    case kScheduleScreenDrawTopB:
      drawTopB(self);
      break;
    case kScheduleScreenDrawEntry:
      drawEntry(self);
      break;
    case kScheduleScreenDrawTouchA:
      drawTouchA(self);
      break;
    case kScheduleScreenDrawTouchB:
      queueIn(layout(self, kScheduleTouchB), kPage, 0);
      break;
    default:
      reinterpret_cast<MemberFn>(function)(self, context);
      break;
    }
  }

  void drawList(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleList), kList, 0);
    if (layout(screen, kScheduleListCursor) != nullptr &&
        guest::read<uint8_t>(screen, kScheduleListCursorShown) != 0 &&
        guest::read<uint8_t>(screen, kScheduleCursorsActive) == 1) {
      queueIn(layout(screen, kScheduleListCursor), kList, 1);
    }
  }

  void drawTopA(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleTopA), kList, 0);
    if (guest::read<uint8_t>(screen, kScheduleTopOverlayShown) != 0) {
      queueIn(layout(screen, kScheduleTopOverlay), kList, 0);
    }
    dim(screen);
  }

  void drawTopB(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleTopB), kList, 0);
    if (guest::read<uint8_t>(screen, kScheduleTopOverlayShown) != 0 &&
        guest::read<uint8_t>(screen, kScheduleTopOverlay2Hidden) == 0) {
      if (guest::read<int32_t>(screen, kScheduleUnk59C) != 0) {
        queueIn(layout(screen, kScheduleTopOverlay2), kList, 0);
      }
      queueIn(layout(screen, kScheduleTopOverlay), kList, 0);
    }
    dim(screen);
  }

  void drawEntry(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleEntryPage), kPage, 0);
    for (uint32_t i = 0; i < 6; ++i) {
      queueIn(layout(screen, kScheduleEntryRows + i * sizeof(uint32_t)), kPage, 1);
    }
    for (uint32_t i = 0; i < 6; ++i) {
      queueIn(layout(screen, kScheduleEntryIcons + i * sizeof(uint32_t)), kPage, 2);
    }
    if (guest::read<uint8_t>(screen, kScheduleCursorsActive) == 1) {
      queueIn(layout(screen, kScheduleEntryCursor), kPage, 3);
    }
  }

  void drawTouchA(const uint8_t *screen) {
    if (layout(screen, kScheduleTouchA) == nullptr) {
      return;
    }
    queueIn(layout(screen, kScheduleTouchA), kPage, 0);
    if (guest::read<uint8_t>(screen, kScheduleTopOverlayShown) != 0 &&
        guest::read<uint8_t>(screen, kScheduleTouchOverlayShown) != 0 &&
        guest::read<int32_t>(screen, kScheduleUnk59C) != 0) {
      queueIn(layout(screen, kScheduleTouchOverlay), kPage, 0);
    }
  }

  static void dim(const uint8_t *screen) {
    const float alpha =
        guest::read<float>(guest::read<uintptr_t>(screen, kScheduleDim) + kScheduleDimAlpha);
    if (alpha > 0.0F) {
      const float rgba[] = {0.0F, 0.0F, 0.0F, alpha};
      guest::function<FillFn>(kScreenFill)(guest::function<GetFn>(kScreenFillsGet)(),
                                           kScheduleDimLane, rgba, 0);
    }
  }

  void *manager_ = nullptr;
  FrameRoots roots_;
};

constinit Notebook notebook;

} // namespace

// ScheduleScreen_Draw's first instruction (hooks.s).
void drawScheduleScreen(void *screen, void *context) {
  notebook.draw(static_cast<uint8_t *>(screen), context);
}

} // namespace z3dmods::mm3d
