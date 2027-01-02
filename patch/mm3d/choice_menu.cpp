// A person's choice is the game's screen under our drawing: the game moves its cursor, refuses what
// the person cannot be given and keeps the answer (decomp docs/ui.md "Choosing for a person").
#include "choice_menu.hpp"

#include "../common/guest.hpp"
#include "item_menu.hpp"
#include "layout_draws.hpp"
#include "menu_text.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"
#include "touch_page.hpp"
#include "ui_widget.hpp"

namespace z3dmods::mm3d {
namespace {

inline constexpr uint32_t kColumns = 6;
inline constexpr uint32_t kEventItemColumn = 5;
inline constexpr MenuPrompt kPrompts[] = {{kMenuTextButtonA, kMenuTextChoose, kButtonA},
                                          {kMenuTextButtonB, kMenuTextCancel, kButtonB}};
inline constexpr size_t kPromptCount = sizeof(kPrompts) / sizeof(kPrompts[0]);

// The hour's page under the clock the game keeps on the top screen.
inline constexpr float kTitleBarHeight = 30.0F;
inline constexpr float kHourScale = (kTopHeight - kTitleBarHeight) / kTopHeight;
inline constexpr PageFrame kHourFrame{(kTopWidth - kHourScale * kTouchWidth) / 2.0F,
                                      kTitleBarHeight, kHourScale};
// Its corner buttons for A and B: no corner here has them, and its text names what to press.
inline constexpr const char *kHourButtons[] = {"btn_quit_g", "btn_advance_g"};
inline constexpr PageFrame kPhotoFrame{kTouchLeft, 0.0F, 1.0F};

uintptr_t active() {
  return guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen);
}

GridCell itemCell(uint32_t column, uint32_t row) {
  if (column < kEventItemColumn) {
    return inventoryCell(column, row);
  }
  return {
      inventoryItem(guest::read<uint8_t>(kEventItemSlots + row * kEventItemSize + kEventItemSlot)),
      false};
}

// The game's cell, which leaves out the masks given away.
GridCell maskCell(uint32_t column, uint32_t row) {
  const auto *button = guest::read<const uint8_t *>(kPresentMaskUiScreen + kPresentMaskCells +
                                                    (row * kColumns + column) * sizeof(uint32_t));
  const auto *icon =
      button == nullptr ? nullptr : guest::read<const uint8_t *>(button, kItemIconButtonIcon);
  const auto frame = icon == nullptr ? static_cast<int32_t>(kItemIconFrameEmpty)
                                     : guest::read<int32_t>(icon, kItemIconFrame);
  return frame == kItemIconFrameEmpty
             ? GridCell{}
             : GridCell{guest::read<uint8_t>(kItemIconItems + static_cast<uint32_t>(frame)), false};
}

constexpr MenuGrid kItems{kColumns, kMenuCellPitch, itemCell};
constexpr MenuGrid kMasks{kColumns, kMenuCellPitch, maskCell};

bool choosing(uintptr_t screen) {
  switch (screen) {
  case kPresentItemUiScreen:
    return guest::read<uint8_t>(screen + kPresentItemState) == kPresentChoosing;
  case kPresentMaskUiScreen:
    return guest::read<uint8_t>(screen + kPresentMaskState) == kPresentChoosing;
  case kPresentPhotoUiScreen:
    return guest::read<uint8_t>(screen + kPresentPhotoState) == kPresentPhotoChoosing;
  default:
    return false;
  }
}

void drawGrid(void *manager, uintptr_t screen, const MenuGrid &grid, int32_t title) {
  if (!choosing(screen)) {
    return;
  }
  MenuCanvas &canvas = beginChoice(manager, title, kPrompts, kPromptCount);
  const uint8_t chosen = drawItemGrid(
      canvas, grid, static_cast<uint32_t>(guest::read<int8_t>(screen + kPresentCursorColumn)),
      static_cast<uint32_t>(guest::read<int8_t>(screen + kPresentCursorRow)));
  drawMenuRule(canvas);
  if (chosen != kItemIconNone) {
    drawItemDetail(canvas, chosen);
  }
}

} // namespace

bool choiceUp() {
  return choosing(active());
}

void clickChoice() {
  const uintptr_t screen = active();
  uint32_t column = 0;
  uint32_t row = 0;
  if ((screen != kPresentItemUiScreen && screen != kPresentMaskUiScreen) ||
      !clickGrid(kItems, column, row)) {
    return;
  }
  auto *present = reinterpret_cast<uint8_t *>(screen);
  guest::write(present, kPresentCursorColumn, static_cast<int8_t>(column));
  guest::write(present, kPresentCursorRow, static_cast<int8_t>(row));
}

void drawPresentItem(void *manager, void * /*layout*/, int32_t /*queue*/, int32_t /*order*/) {
  drawGrid(manager, kPresentItemUiScreen, kItems, kMenuTextChooseItem);
}

void drawPresentMask(void *manager, void * /*layout*/, int32_t /*queue*/, int32_t /*order*/) {
  drawGrid(manager, kPresentMaskUiScreen, kMasks, kMenuTextChooseMask);
}

void drawPresentPhoto(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  kPhotoFrame.place(layout);
  drawLayoutGame(manager, layout, kDrawQueueTop2, order);
}

// The game looks for a touch where its own page has the hours (docs/ui.md "Choosing the hour").
void readLapTimeTouch(void *status) {
  const auto back = [status](uint32_t at, float from, float most) {
    const float touch =
        (static_cast<float>(guest::read<uint16_t>(status, at)) - from) / kHourFrame.scale;
    guest::write(status, at,
                 static_cast<uint16_t>(touch <= 0.0F  ? 0.0F
                                       : touch > most ? most
                                                      : touch + 0.5F));
  };
  back(kTouchStatusX, kHourFrame.left, kTouchWidth - 1.0F);
  back(kTouchStatusY, kHourFrame.top, kTopHeight - 1.0F);
}

void drawLapTime(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  kHourFrame.place(layout);
  for (const char *const name : kHourButtons) {
    if (uint8_t *const button = ui::find(layout, name); button != nullptr) {
      ui::setVisible(button, false);
    }
  }
  drawLayoutGame(manager, layout, kDrawQueueTop2, order);
}

} // namespace z3dmods::mm3d
