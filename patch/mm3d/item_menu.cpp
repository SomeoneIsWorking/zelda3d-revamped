// The Items and Masks tabs as the mockups draw them: a grid of six by four at the left, the
// game's cells from SaveData.itemGrid (five a row, the sixth column empty) or maskGrid; right of
// the rule the cursor's item large with its name and description, and the slots under it.
#include "item_menu.hpp"

#include "../common/guest.hpp"
#include "menu_pointer.hpp"
#include "menu_text.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

namespace z3dmods::mm3d {
namespace {

inline constexpr uint32_t kGridColumns = 6;
inline constexpr uint32_t kGridRows = 4;
inline constexpr uint32_t kItemColumns = 5;
inline constexpr float kCellIcon = 20.0F;
// The rule between the grid and the detail.
inline constexpr float kRuleX = 196.0F;
inline constexpr float kRuleTop = 34.0F;
inline constexpr float kRuleHeight = 180.0F;
// The detail: the large cell, the name and the description, and the slots.
inline constexpr float kDetailLeft = 206.0F;
inline constexpr float kDetailTop = 36.0F;
inline constexpr float kBigIcon = 30.0F;
inline constexpr float kNameLeft = 254.0F;
inline constexpr float kNameMiddle = 50.0F;
inline constexpr float kNameSize = 14.0F;
inline constexpr float kAmmoMiddle = 68.0F;
inline constexpr float kAmmoSize = 9.0F;
inline constexpr float kAmmoGap = 4.0F;
inline constexpr float kAmmoDigits = 0.9F;
// A transformation mask's kind on the ammo line's place, and the masks' note under the grid.
inline constexpr float kGridNoteLeft = 12.0F;
inline constexpr float kGridNoteMiddle = 209.0F;
inline constexpr float kGridNoteSize = 8.0F;
inline constexpr float kDescriptionTop = 86.0F;
inline constexpr float kDescriptionSize = 10.0F;
inline constexpr float kSlotsTop = 140.0F;
inline constexpr MenuPrompt kPrompts[] = {{&kAtlasPillSlot, 262.0F, kMenuTextAssign, 0},
                                          kMenuClose};

// The detail's texts.
constinit MenuText name;
constinit MenuText description{TextRoom::Paragraph};
constinit MenuText ammoLabel;
constinit MenuText gridNote;

inline constexpr int32_t kNoUpgrade = -1;

// The line under an item's name: its label and the upgrade whose level holds its capacity.
struct AmmoLine {
  int32_t label;
  int32_t upgrade;
};

// The bow and its arrows count the quiver's, bombs and bombchus the bomb bag's (decomp docs/hud.md
// "Ammo and its capacity"); beans are not held to one; other items have no line.
bool ammoLine(uint8_t item, AmmoLine &out) {
  switch (item) {
  case kItemBow:
  case kItemArrowFire:
  case kItemArrowIce:
  case kItemArrowLight:
    out = {kMenuTextAmmoQuiver, kUpgradeQuiver};
    return true;
  case kItemBomb:
  case kItemBombchu:
    out = {kMenuTextAmmoBombBag, kUpgradeBombBag};
    return true;
  case kItemDekuStick:
    out = {kMenuTextAmmoCarried, kUpgradeSticks};
    return true;
  case kItemDekuNut:
    out = {kMenuTextAmmoCarried, kUpgradeNuts};
    return true;
  case kItemMagicBeans:
    out = {kMenuTextAmmoCarried, kNoUpgrade};
    return true;
  default:
    return false;
  }
}

// The game's capacity at the save's level of the upgrade.
uint32_t capacity(int32_t upgrade) {
  const uint8_t *save = reinterpret_cast<uint8_t *>(kCommonData) + kCommonSave;
  const auto index = static_cast<uint32_t>(upgrade);
  const uint32_t mask = guest::read<uint32_t>(kUpgradeMasks + index * sizeof(uint32_t));
  const uint8_t shift = guest::read<uint8_t>(kUpgradeShifts + index);
  const uint32_t level = (guest::read<uint32_t>(save, kSaveUpgrades) & mask) >> shift;
  return guest::read<uint16_t>(kUpgradeCapacities +
                               (index * kUpgradeLevels + level) * sizeof(uint16_t));
}

bool transformation(uint8_t item) {
  return item >= kItemMaskDeku && item <= kItemMaskFierceDeity;
}

uint32_t ammo(uint8_t item) {
  return guest::function<uint8_t (*)(uint32_t)>(kInventoryGetAmmo)(item);
}

uint8_t slotItem(uint8_t slot) {
  return guest::function<uint8_t (*)(uint32_t)>(kInventoryGetSlotItem)(slot);
}

bool hasCount(uint8_t slot) {
  return guest::function<uint8_t (*)(uint32_t)>(kInventorySlotAmmoIndex)(slot) != kItemIconNone;
}

} // namespace

void clickItemMenu(MenuTab tab, uintptr_t screen) {
  MenuPoint at{};
  if (!menuPress(at) || at.x < kMenuGridLeft || at.y < kMenuGridTop) {
    return;
  }
  const auto column = static_cast<uint32_t>((at.x - kMenuGridLeft) / kMenuCellPitch);
  const auto row = static_cast<uint32_t>((at.y - kMenuGridTop) / kMenuCellPitch);
  const float left = kMenuGridLeft + kMenuCellPitch * static_cast<float>(column);
  const float top = kMenuGridTop + kMenuCellPitch * static_cast<float>(row);
  const bool inCell = at.x < left + kAtlasCell.width && at.y < top + kAtlasCell.height;
  const uint32_t columns = tab == MenuTab::Masks ? kGridColumns : kItemColumns;
  if (!inCell || column >= columns || row >= kGridRows) {
    return;
  }
  takeMenuPress();
  auto *itemScreen = reinterpret_cast<uint8_t *>(screen);
  guest::write(itemScreen, kItemScreenCursorColumn, static_cast<int8_t>(column));
  guest::write(itemScreen, kItemScreenCursorRow, static_cast<int8_t>(row));
}

// The game's ItemScreen_Update and ItemScreen_StepColumn, from hooks.s.
void updateItemScreenGame(void *screen, void *context);
void stepItemColumnGame(void *screen, void *input, int32_t step, int32_t first, int32_t last);

namespace {
using StepFn = void (*)(void *screen, void *input, int32_t step, int32_t first, int32_t last);
using ShowTextFn = void (*)(void *screen, void *input);

struct GridCell {
  int32_t column;
  int32_t row;
};

// A cell's middle on the top screen, which its layout's root carries (item_screens.cpp).
MenuPoint cellMiddle(uintptr_t screen, uint32_t cell) {
  const uint8_t *root =
      ui::root(guest::read<void *>(screen + kItemScreenCells + cell * sizeof(uint32_t)));
  return {guest::read<float>(root, kUiWidgetTranslate),
          guest::read<float>(root, kUiWidgetTranslate + sizeof(float))};
}

// The cell of the game's own Items or Masks screen under the point.
bool cellAt(uintptr_t screen, const MenuPoint &at, GridCell &found) {
  const uint32_t columns = screen == kMasksUiScreen ? kGridColumns : kItemColumns;
  const float reach = (cellMiddle(screen, 1).x - cellMiddle(screen, 0).x) / 2.0F;
  for (uint32_t row = 0; row < kGridRows; ++row) {
    for (uint32_t column = 0; column < columns; ++column) {
      const MenuPoint middle = cellMiddle(screen, row * columns + column);
      if (at.x >= middle.x - reach && at.x < middle.x + reach && at.y >= middle.y - reach &&
          at.y < middle.y + reach) {
        found = {static_cast<int32_t>(column), static_cast<int32_t>(row)};
        return true;
      }
    }
  }
  return false;
}

bool browsing(uintptr_t screen) {
  return guest::read<uint8_t>(screen + kItemScreenState) == kItemScreenBrowsing;
}

void stepToPress(void *screen, void *input) {
  const auto at = reinterpret_cast<uintptr_t>(screen);
  MenuPoint press{};
  GridCell cell{};
  if (singleScreenMenus() || !browsing(at) || !menuPress(press) || !cellAt(at, press, cell)) {
    return;
  }
  takeMenuPress();
  stepItemColumnGame(screen, input, cell.column - guest::read<int8_t>(at + kItemScreenCursorColumn),
                     0, guest::read<uint8_t>(at + kItemScreenButtonColumn));
  guest::function<StepFn>(kItemScreenStepRow)(
      screen, input, cell.row - guest::read<int8_t>(at + kItemScreenCursorRow), 0, kGridRows - 1);
  guest::function<ShowTextFn>(kItemScreenShowText)(screen, input);
}

// Inside ItemScreen_Update, whose Left and Right are the only steps made under it; the step's
// other two callers (0x5BC8F8 and 0x5BDA24's functions) run outside it.
bool inItemUpdate = false;
} // namespace

bool itemScreenTakes(const MenuPoint &at) {
  const auto screen = guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen);
  GridCell cell{};
  return !browsing(screen) || !cellAt(screen, at, cell);
}

void updateItemScreen(void *screen, void *context) {
  stepToPress(screen, context);
  const bool outer = inItemUpdate;
  inItemUpdate = true;
  updateItemScreenGame(screen, context);
  inItemUpdate = outer;
}

void stepItemColumn(void *screen, void *input, int32_t step, int32_t first, int32_t last) {
  // ItemScreen_Update's `last` is the screen's buttonColumn, one past its grid: 5 on Items, 6 on
  // Masks.
  stepItemColumnGame(screen, input, step, first,
                     inItemUpdate && singleScreenMenus() ? last - 1 : last);
}

void drawItemMenu(void *manager, MenuTab tab, uintptr_t screen) {
  MenuCanvas &canvas =
      beginMenu(manager, tab, true, kPrompts, sizeof(kPrompts) / sizeof(kPrompts[0]));
  const bool masks = tab == MenuTab::Masks;
  const uint8_t *save = reinterpret_cast<uint8_t *>(kCommonData) + kCommonSave;
  const uint32_t columns = masks ? kGridColumns : kItemColumns;
  const auto cursorColumn =
      static_cast<uint32_t>(guest::read<int8_t>(screen + kItemScreenCursorColumn));
  const auto cursorRow = static_cast<uint32_t>(guest::read<int8_t>(screen + kItemScreenCursorRow));
  uint8_t chosen = kItemIconNone;
  for (uint32_t row = 0; row < kGridRows; ++row) {
    for (uint32_t column = 0; column < kGridColumns; ++column) {
      const float left = kMenuGridLeft + kMenuCellPitch * static_cast<float>(column);
      const float top = kMenuGridTop + kMenuCellPitch * static_cast<float>(row);
      const uint8_t cell =
          column >= columns ? kItemIconNone
                            : guest::read<uint8_t>(save, (masks ? kSaveMaskGrid : kSaveItemGrid) +
                                                             row * columns + column);
      // A mask cell holds its place among the masks, which follow the items' slots.
      const uint8_t slot =
          cell == kItemIconNone || !masks ? cell : static_cast<uint8_t>(kMaskSlotsFirst + cell);
      const uint8_t item = slot == kItemIconNone ? kItemIconNone : slotItem(slot);
      if (item == kItemIconNone) {
        canvas.piece(kAtlasCellEmpty, left, top);
      } else {
        canvas.piece(kAtlasCell, left, top);
        canvas.item(item, left + kAtlasCell.width / 2.0F, top + kAtlasCell.height / 2.0F, kCellIcon,
                    hasCount(slot));
      }
      if (row == cursorRow && column == cursorColumn && column < columns) {
        canvas.piece(kAtlasCursor, left - kMenuCursorGrow, top - kMenuCursorGrow);
        chosen = item;
      }
    }
  }
  canvas.piece(kAtlasRule, kRuleX, kRuleTop, 1.0F, kRuleHeight);
  if (masks) {
    canvas.text(gridNote, kMenuTextTransformationRow, kGridNoteLeft, kGridNoteMiddle, Align::Left,
                kGridNoteSize, Ink::Faded);
  }
  if (chosen != kItemIconNone) {
    canvas.piece(kAtlasCellBig, kDetailLeft, kDetailTop);
    canvas.item(chosen, kDetailLeft + kAtlasCellBig.width / 2.0F,
                kDetailTop + kAtlasCellBig.height / 2.0F, kBigIcon, false);
    canvas.text(name, kMenuTextItemName + chosen, kNameLeft, kNameMiddle, Align::Left, kNameSize,
                Ink::Dark);
    if (AmmoLine line{}; ammoLine(chosen, line)) {
      const float width = canvas.text(ammoLabel, line.label, kNameLeft, kAmmoMiddle, Align::Left,
                                      kAmmoSize, Ink::Faded);
      drawMenuCount(canvas, ammo(chosen), line.upgrade == kNoUpgrade ? 0 : capacity(line.upgrade),
                    kNameLeft + width + kAmmoGap, kAmmoMiddle, kAmmoDigits);
    } else if (transformation(chosen)) {
      canvas.text(ammoLabel, kMenuTextTransformation, kNameLeft, kAmmoMiddle, Align::Left,
                  kAmmoSize, Ink::Faded);
    }
    canvas.text(description, kMenuTextItemDescription + chosen, kDetailLeft, kDescriptionTop,
                Align::Left, kDescriptionSize, Ink::Dark);
  }
  drawMenuSlots(canvas, kDetailLeft, kSlotsTop, chosen, 0);
}

} // namespace z3dmods::mm3d
