// The Items and Masks screens on the top screen (decomp docs/items.md "On the top screen"): their
// draws queue the game's own touch layouts there, the grid under the title bar against the app's
// slots (hud.toml, which replace the item buttons' column, hidden with its icons and the cursor
// while it is on it) and over the item's model, the Masks
// and Items tabs down the left at full size with Return in the bottom left corner, and the item's
// description, play's message box, under the grid. The game hit-tests where it
// draws, so the stylus spreads across the top screen as at file select (top_touch_screen.cpp
// readTouch).
#include "../common/guest.hpp"
#include "choice_menu.hpp"
#include "item_menu.hpp"
#include "pause_menu.hpp"
#include "layout_draws.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"
#include "touch_page.hpp"
#include "ui_widget.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// The game's, from hooks.s.
bool itemScreenReadyGame(void *screen, void *context);
void prepareItemScreenGame(void *screen, void *context);

namespace {

using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);

// The title bar ("Items" and the clock) the screens keep along the top screen's top.
inline constexpr float kTitleBarHeight = 30.0F;
// The left edge of the app's slots on these screens (hud.toml).
inline constexpr float kPanelLeft = 294.0F;
// The grid ends here in the touch screen's pixels, where the item buttons' column starts.
inline constexpr float kGridRight = 255.0F;
// The grid's bottom in the touch screen's pixels, above the tabs.
inline constexpr float kGridBottom = 200.0F;
inline constexpr float kPageScale = 0.75F;
inline constexpr PageFrame kFrame{kPanelLeft - kPageScale * kGridRight, kTitleBarHeight,
                                  kPageScale};
inline constexpr float kGridBottomOnTop = kFrame.y(kGridBottom);
// Return's place on the touch screen, which it keeps on the top screen, and its right edge.
inline constexpr float kReturnX = 0.0F;
inline constexpr float kReturnY = 202.0F;
inline constexpr float kReturnRight = 58.0F;
// The tabs' touch areas' top left on the touch screen, Masks then Items (their bb panes), and where
// they go: one under the other left of the grid.
inline constexpr float kTabsY = 206.0F;
inline constexpr float kTabX[2] = {61.4F, 157.4F};
inline constexpr float kTabsLeft = 4.0F;
inline constexpr float kTabsTop = kTitleBarHeight + 10.0F;
inline constexpr float kTabPitch = 44.0F;
// Play's message box: its root in its middle, 80 high with its margins.
inline constexpr float kWindowHeight = 80.0F;
inline constexpr float kDescriptionScale = (kTopHeight - kGridBottomOnTop) / kWindowHeight;
inline constexpr float kDescriptionX = (kReturnRight + kPanelLeft) / 2.0F;
inline constexpr float kDescriptionY = (kGridBottomOnTop + kTopHeight) / 2.0F;

void queueTop(void *manager, void *layout, int32_t order) {
  guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(manager, layout, kDrawQueueTop2, order);
}

// The page, with Return and the tabs kept off its scale at their own places, each tab's touch area
// (its bb pane) with it. Found once for each page layout.
class Page {
public:
  void place(void *layout) {
    kFrame.place(layout);
    if (layout != layout_) {
      layout_ = layout;
      return_ = ui::find(layout, "btn_return_l");
      tabs_[0] = ui::find(layout, "btn_omen_l");
      tabs_[1] = ui::find(layout, "btn_item_l");
      areas_[0] = ui::find(layout, "bb_item_omen_pane00");
      areas_[1] = ui::find(layout, "bb_item_omen_pane01");
      column_ = ui::find(layout, "right_item_set_l");
    }
    if (column_ != nullptr) {
      ui::hide(column_);
    }
    kFrame.unscale(return_, kReturnX, kReturnY, kReturnX, kReturnY);
    for (size_t i = 0; i < 2; ++i) {
      const float toY = kTabsTop + kTabPitch * static_cast<float>(i);
      kFrame.unscale(tabs_[i], kTabX[i], kTabsY, kTabsLeft, toY);
      kFrame.moveArea(areas_[i], kTabX[i], kTabsY, kTabsLeft, toY);
    }
  }

private:
  void *layout_ = nullptr;
  uint8_t *return_ = nullptr;
  uint8_t *tabs_[2] = {};
  uint8_t *areas_[2] = {};
  uint8_t *column_ = nullptr;
};

// Play's message box between Return and the panel while an item screen is up, and back at the
// game's place after.
class Description {
public:
  void place(void *window, bool shown) {
    uint8_t *root = ui::root(window);
    const float x = guest::read<float>(root, kUiWidgetTranslate);
    const float y = guest::read<float>(root, kUiWidgetTranslate + sizeof(float));
    const bool placed = window == window_ && x == kDescriptionX && y == kDescriptionY;
    if (!placed) {
      window_ = window;
      gameX_ = x;
      gameY_ = y;
      gameScale_ = guest::read<float>(root, kUiWidgetScale);
    }
    if (shown) {
      ui::place(root, kDescriptionX, kDescriptionY, kDescriptionScale);
    } else if (placed) {
      ui::place(root, gameX_, gameY_, gameScale_);
    }
  }

private:
  void *window_ = nullptr;
  float gameX_ = 0.0F;
  float gameY_ = 0.0F;
  float gameScale_ = 1.0F;
};

constinit FrameRoots roots;
constinit Page pages[2];
constinit Description description;

// The game's own parts, which the single-screen tabs draw in their place.
void drawPlaced(void *manager, void *layout, int32_t order) {
  if (singleScreenMenus()) {
    return;
  }
  roots.place(layout, kFrame);
  queueTop(manager, layout, order);
}

} // namespace

// MessageMgr_DrawWindow's queueing of play's message box, on the top screen (layout_draws.cpp); the
// single-screen tabs show the description themselves, and the room of pages has none.
void drawMessageWindow(void *manager, void *window, int32_t queue, int32_t order) {
  const auto active = guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen);
  const bool itemScreen = active == kItemsUiScreen || active == kMasksUiScreen;
  if ((itemScreen && singleScreenMenus()) || roomUp() || choiceUp()) {
    return;
  }
  description.place(window, itemScreen);
  guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(manager, window, queue, order);
}

// ItemScreen_DrawCursor's queueing of the cursor's frames, but on the item buttons' column.
void drawItemCursor(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  const auto screen = guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen);
  if ((screen == kItemsUiScreen || screen == kMasksUiScreen) &&
      guest::read<int8_t>(screen + kItemScreenCursorColumn) ==
          static_cast<int8_t>(guest::read<uint8_t>(screen + kItemScreenButtonColumn))) {
    return;
  }
  drawPlaced(manager, layout, order);
}

// ItemScreen_DrawBase's queueing of the held icons and the two others.
void drawItemBase(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  drawPlaced(manager, layout, order);
}

// ItemScreen_DrawBase's queueing of the item buttons' icons, not drawn: the app's slots replace
// them.
void skipItemButtonIcon(void * /*manager*/, void * /*layout*/, int32_t /*queue*/,
                        int32_t /*order*/) {
}

// ItemScreen_Draw's and MaskScreen_Draw's queueing of their cells.
void drawItemCell(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  drawPlaced(manager, layout, order);
}

// ItemScreen_IsReady and ItemScreen_Prepare overridden (hooks.s): play's still picture, with the
// item under the cursor large before it, is behind these screens; the room of pages has play itself
// behind it, as over the Gear screen, and takes no picture, which would hold the room too.
bool itemScreenReady(void *screen, void *context) {
  return roomMenus() || itemScreenReadyGame(screen, context);
}

void prepareItemScreen(void *screen, void *context) {
  if (!roomMenus()) {
    prepareItemScreenGame(screen, context);
  }
}

// ItemScreen_ShowText's call of UiModel_Set (hooks.s): the single-screen menus have their own page
// where the item turns.
void showItemModel(void *system, uint32_t model) {
  guest::function<void (*)(void *, uint32_t)>(kUiModelSet)(
      system, singleScreenMenus() ? static_cast<uint32_t>(kUiModelNone) : model);
}

// ItemScreen_DrawBase's queueing of the still picture.
void drawItemBackdrop(void *manager, void *layout, int32_t queue, int32_t order) {
  if (!roomMenus()) {
    drawLayoutGame(manager, layout, queue, order);
  }
}

// ItemScreen_Draw's queueing of the Items page.
void drawItemsPage(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  if (roomUp()) {
    drawRoomMenu(manager);
    return;
  }
  if (singleScreenMenus()) {
    drawItemMenu(manager, MenuTab::Items, kItemsUiScreen);
    return;
  }
  pages[0].place(layout);
  queueTop(manager, layout, order);
}

// MaskScreen_Draw's queueing of the Masks page.
void drawMasksPage(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  if (roomUp()) {
    drawRoomMenu(manager);
    return;
  }
  if (singleScreenMenus()) {
    drawItemMenu(manager, MenuTab::Masks, kMasksUiScreen);
    return;
  }
  pages[1].place(layout);
  queueTop(manager, layout, order);
}

} // namespace z3dmods::mm3d
