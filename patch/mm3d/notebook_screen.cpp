// The Bombers' Notebook on the top screen (decomp docs/ui.md "Bombers' Notebook"): its draw, in
// place of the game's, queues the top screen's page and the touch screen's page and leaves out the
// touch backdrop. Pages shows one of them at a time at full size, X turning between them; the
// single-screen menus draw the Notebook tab instead (notebook_menu.cpp). The game hit-tests the
// touch page where it draws it, so the stylus spreads across the top screen (top_touch_screen.cpp
// readTouch).
#include "notebook_screen.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "notebook_menu.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"
#include "touch_page.hpp"
#include "ui_widget.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);
using GetFn = void *(*)();
using FillFn = void (*)(void *fills, int32_t lane, const float *rgba, int32_t order);

using MemberFn = void (*)(void *self, void *context);

// Where each page goes and what is drawn. Both pages are on queue 1, drawn once clipped to each
// rect, as its screen's edges clipped it and the title bar covered the list's top.
struct Arrangement {
  PageFrame top;
  PageFrame touch;
  // The entry's rows, stamps and cursor along its steps' line.
  PageFrame steps;
  bool showTop;
  bool showTouch;
  bool titleBar;
  TopRect clips[2];
  uint32_t clipCount;
};

inline constexpr PageFrame kFullTop{0.0F, 0.0F, 1.0F};
inline constexpr PageFrame kFullTouch{kTouchLeft, 0.0F, 1.0F};
inline constexpr Arrangement kTopPage{kFullTop, kFullTouch, kFullTouch, true, false, true, {}, 0};
// The touch page's own top, without the title bar over it.
inline constexpr Arrangement kTouchPage{
    kFullTop,
    kFullTouch,
    kFullTouch,
    false,
    true,
    false,
    {{kFullTouch.x(0.0F), 0.0F, kFullTouch.x(kTouchWidth), kTopHeight}},
    1};

// A pointer to member function at `field`: its function, then the object's adjustment times two,
// odd when the function is a vtable offset. The object and the function, or no function.
struct Member {
  uint8_t *self;
  uintptr_t function;
};

Member member(uint8_t *screen, uint32_t field) {
  auto function = guest::read<uintptr_t>(screen, field);
  const auto adjust = guest::read<int32_t>(screen, field + sizeof(uint32_t));
  uint8_t *self = screen + (adjust >> 1);
  if ((adjust & 1) != 0) {
    function = guest::read<uintptr_t>(guest::read<uintptr_t>(self, 0) + function);
  } else if (function == 0) {
    return {self, 0};
  }
  return {self, function};
}

void runMember(uint8_t *screen, uint32_t field, void *context) {
  const Member run = member(screen, field);
  if (run.function != 0) {
    reinterpret_cast<MemberFn>(run.function)(run.self, context);
  }
}

// The title bar's day and clock from the save, day 0 at 6:00 while the clock is stopped.
void showClock(void *titleBar, void *play, float step) {
  if (titleBar == nullptr) {
    return;
  }
  const uint8_t *save = reinterpret_cast<uint8_t *>(kCommonData) + kCommonSave;
  auto day = guest::read<int32_t>(save, kSaveDay);
  auto time = guest::read<uint16_t>(save, kSaveTime);
  if (day < 1 || guest::function<int32_t (*)(void *)>(kPlayClockStopped)(play) != 0) {
    day = 0;
    time = static_cast<uint16_t>(kClockStoppedTime);
  }
  guest::function<void (*)(void *, int32_t)>(kUiTitleBarSetDay)(titleBar, day);
  guest::function<void (*)(void *, uint16_t)>(kUiTitleBarSetTime)(titleBar, time);
  ui::calc(titleBar, step);
}

bool notebookUp() {
  return guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen) == kScheduleUiScreen;
}

bool pagesChosen() {
  return !singleScreenMenus();
}

// Pages' page: the top screen's (the list or the days' table) or the touch screen's (the entry).
class Pages {
public:
  // Before the notebook's update reads play's buttons this frame: X turns the page, B on the
  // entry's page turns back, and neither reaches the notebook.
  void takeButtons(uint8_t *play, uint8_t view) {
    const auto frame = guest::read<uint32_t>(play, kPlayFrames);
    if (frame - frame_ > 1) {
      touchPage_ = false;
      view_ = view;
    }
    frame_ = frame;
    const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed) |
                             guest::read<uint32_t>(play, kPlayInputPressed2);
    pick_ = !touchPage_ && view == kScheduleViewEvents && (pressed & kButtonA) != 0;
    uint32_t taken = 0;
    if ((pressed & kButtonX) != 0) {
      touchPage_ = !touchPage_;
      taken = kButtonX;
    } else if (touchPage_ && (pressed & kButtonB) != 0) {
      touchPage_ = false;
      taken = kButtonB;
    }
    const uint32_t fields[] = {kPlayInputPressed, kPlayInputPressed2};
    for (const uint32_t field : fields) {
      guest::write<uint32_t>(play, field, guest::read<uint32_t>(play, field) & ~taken);
    }
  }

  // After it: a change of view shows the new view's top page, but A on an event opens its
  // person's entry.
  void viewSeen(uint8_t view) {
    if (view != view_) {
      touchPage_ = pick_;
      view_ = view;
    }
    pick_ = false;
  }

  void readTouch(void *status) {
    if (touchPage_) {
      return;
    }
    if (guest::read<uint8_t>(status, kTouchStatusTouched) != 0) {
      guest::write<uint8_t>(status, kTouchStatusTouched, 0);
      touchPage_ = true;
    }
  }

  [[nodiscard]] const Arrangement &arrangement() const {
    return touchPage_ ? kTouchPage : kTopPage;
  }

private:
  bool touchPage_ = false;
  bool pick_ = false;
  uint8_t view_ = kScheduleViewEvents;
  uint32_t frame_ = 0;
};

constinit Pages pages;

class Notebook {
public:
  void draw(uint8_t *screen, void *context) {
    const auto owner = guest::read<uintptr_t>(context, kScheduleGateOwner);
    const auto object = guest::read<uintptr_t>(owner + kScheduleGateObject);
    if (object == 0 || guest::read<uint8_t>(object + kScheduleGateMode) != kScheduleGateValue) {
      return;
    }
    manager_ = guest::function<GetFn>(kLayoutDrawManagerGet)();
    if (!pagesChosen()) {
      drawNotebookMenu(manager_, screen);
      return;
    }
    at_ = &pages.arrangement();
    queue(layout(screen, kScheduleTopBackground), 0, kDrawQueueTopBack);
    if (at_->showTop) {
      runDraw(screen, kScheduleDrawTop, context);
    }
    if (at_->showTouch) {
      runDraw(screen, kScheduleDrawTouch, context);
    }
    for (uint32_t i = 0; i < at_->clipCount; ++i) {
      clipTopQueue1(at_->clips[i]);
    }
    if (at_->titleBar) {
      queue(layout(screen, kScheduleTitleBar), 0);
    }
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

  // The draws the arrangement places run as ours, any other as the game's.
  void runDraw(uint8_t *screen, uint32_t field, void *context) {
    const Member run = member(screen, field);
    uint8_t *self = run.self;
    switch (run.function) {
    case 0:
      break;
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
      queueIn(layout(self, kScheduleTouchB), at_->touch, 0);
      break;
    default:
      reinterpret_cast<MemberFn>(run.function)(self, context);
      break;
    }
  }

  void drawList(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleList), at_->top, 0);
    if (layout(screen, kScheduleListCursor) != nullptr &&
        guest::read<uint8_t>(screen, kScheduleListCount) != 0 &&
        guest::read<uint8_t>(screen, kScheduleCursorsActive) == 1) {
      queueIn(layout(screen, kScheduleListCursor), at_->top, 1);
    }
  }

  void drawTopA(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleTopA), at_->top, 0);
    if (guest::read<uint8_t>(screen, kScheduleTopOverlayShown) != 0) {
      queueIn(layout(screen, kScheduleTopOverlay), at_->top, 0);
    }
    dim(screen);
  }

  void drawTopB(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleTopB), at_->top, 0);
    if (guest::read<uint8_t>(screen, kScheduleTopOverlayShown) != 0 &&
        guest::read<uint8_t>(screen, kScheduleTopOverlay2Hidden) == 0) {
      if (guest::read<int32_t>(screen, kScheduleUnk59C) != 0) {
        queueIn(layout(screen, kScheduleTopOverlay2), at_->top, 0);
      }
      queueIn(layout(screen, kScheduleTopOverlay), at_->top, 0);
    }
    dim(screen);
  }

  void drawEntry(const uint8_t *screen) {
    queueIn(layout(screen, kScheduleEntryPage), at_->touch, 0);
    for (uint32_t i = 0; i < 6; ++i) {
      queueIn(layout(screen, kScheduleEntryRows + i * sizeof(uint32_t)), at_->steps, 1);
    }
    for (uint32_t i = 0; i < 6; ++i) {
      queueIn(layout(screen, kScheduleEntryIcons + i * sizeof(uint32_t)), at_->steps, 2);
    }
    if (guest::read<uint8_t>(screen, kScheduleCursorsActive) == 1) {
      queueIn(layout(screen, kScheduleEntryCursor), at_->steps, 3);
    }
  }

  void drawTouchA(const uint8_t *screen) {
    if (layout(screen, kScheduleTouchA) == nullptr) {
      return;
    }
    queueIn(layout(screen, kScheduleTouchA), at_->touch, 0);
    if (guest::read<uint8_t>(screen, kScheduleTopOverlayShown) != 0 &&
        guest::read<uint8_t>(screen, kScheduleTouchOverlayShown) != 0 &&
        guest::read<int32_t>(screen, kScheduleUnk59C) != 0) {
      queueIn(layout(screen, kScheduleTouchOverlay), at_->touch, 0);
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
  const Arrangement *at_ = nullptr;
  FrameRoots roots_;
};

constinit Notebook notebook;

inline constexpr int32_t kNewsSpeed = 5;

} // namespace

// ScheduleScreen_Update as the game runs it (decomp docs/ui.md), Pages' or the Notebook tab's
// buttons taken first.
static void stepScheduleScreen(void *self, void *context) {
  auto *screen = static_cast<uint8_t *>(self);
  auto *owner = guest::read<uint8_t *>(context, kScheduleGateOwner);
  const auto step = guest::read<float>(owner, kScheduleUpdateStep);
  if (guest::read<uintptr_t>(owner, kScheduleGateObject) != 0) {
    const bool pagesUp = pagesChosen();
    auto *play = guest::read<uint8_t *>(owner, kScheduleGateObject);
    if (pagesUp) {
      pages.takeButtons(play, guest::read<uint8_t>(screen, kScheduleView));
    } else {
      updateNotebookMenu(screen, play);
    }
    const auto latch = guest::read<uint32_t>(screen, kScheduleLatch);
    const auto latched = guest::read<uint32_t>(screen, kScheduleLatched);
    guest::write<uint32_t>(screen, kScheduleLatch, 0);
    guest::write<uint32_t>(screen, kScheduleLatched, latch);
    guest::write<uint32_t>(screen, kScheduleLatchedNew, latch & ~latched);
    const uint32_t backgrounds[] = {kScheduleTopBackground, kScheduleTouchBackground};
    for (const uint32_t field : backgrounds) {
      if (void *background = guest::read<void *>(screen, field)) {
        ui::calc(background, step);
      }
    }
    runMember(screen, kScheduleUpdateTop, context);
    runMember(screen, kScheduleUpdateTouch, context);
    guest::function<MemberFn>(kScheduleScreenUpdateCommon)(screen, context);
    if (pagesUp) {
      pages.viewSeen(guest::read<uint8_t>(screen, kScheduleView));
    }
    if (play != nullptr && guest::read<uint8_t>(play, kScheduleGateMode) == kScheduleGateValue) {
      showClock(guest::read<void *>(screen, kScheduleTitleBar), play, step);
      guest::function<void (*)(void *)>(kPlayUiUpdated)(play);
    }
  }
  if (guest::read<uint8_t>(screen, kScheduleTopOverlay2Hidden) != 0) {
    const auto timer = guest::read<float>(screen, kScheduleOverlayTimer);
    if (timer != 0.0F) {
      guest::write(screen, kScheduleOverlayTimer, timer - step);
    }
  }
}

// ScheduleScreen_Update, overridden. Opened by the game to show what has just been written in it,
// the notebook runs that show several times as fast.
void updateScheduleScreen(void *self, void *context) {
  const bool showing = (guest::read<uint8_t>(kScheduleNewsMade) & 1U) != 0 &&
                       guest::read<int16_t>(kScheduleNews + kScheduleNewsLast) >= 0;
  const int32_t steps = showing ? kNewsSpeed : 1;
  for (int32_t i = 0; i < steps; ++i) {
    stepScheduleScreen(self, context);
  }
}

void readNotebookTouch(void *status) {
  if (notebookUp() && pagesChosen()) {
    pages.readTouch(status);
  }
}

// ScheduleScreen_Draw's first instruction (hooks.s).
void drawScheduleScreen(void *screen, void *context) {
  notebook.draw(static_cast<uint8_t *>(screen), context);
}

} // namespace z3dmods::mm3d
