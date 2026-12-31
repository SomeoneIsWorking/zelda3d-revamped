// The Items and Masks tabs as the mockups draw them: a grid at the left, the game's cells from
// SaveData.itemGrid (five by four) or maskGrid (six by four); right of the rule the cursor's item
// large with its name and description, and the slots under it.
#include "item_menu.hpp"

#include "../common/guest.hpp"
#include "menu_pointer.hpp"
#include "menu_text.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

namespace z3dmods::mm3d {
namespace {

inline constexpr uint32_t kItemColumns = 5;
inline constexpr uint32_t kMaskColumns = 6;
// Five columns take the room of six.
inline constexpr float kItemPitch = kMenuCellPitch * 6.0F / 5.0F;
// The detail: the large cell, the name and the description, and the slots.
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
// A taken item's icon, times its size in the cell.
inline constexpr float kTakenGrow = 1.25F;

constinit bool taken = false;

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

bool hasCount(uint8_t slot) {
  return guest::function<uint8_t (*)(uint32_t)>(kInventorySlotAmmoIndex)(slot) != kItemIconNone;
}

// The item in an inventory slot, none in no slot.
GridCell slotCell(uint8_t slot) {
  return slot == kItemIconNone ? GridCell{} : GridCell{inventoryItem(slot), hasCount(slot)};
}

const uint8_t *save() {
  return reinterpret_cast<const uint8_t *>(kCommonData) + kCommonSave;
}

GridCell itemsCell(uint32_t column, uint32_t row) {
  return slotCell(guest::read<uint8_t>(save(), kSaveItemGrid + row * kItemColumns + column));
}

// A mask cell holds its place among the masks, which follow the items' slots.
GridCell masksCell(uint32_t column, uint32_t row) {
  const uint8_t place = guest::read<uint8_t>(save(), kSaveMaskGrid + row * kMaskColumns + column);
  return place == kItemIconNone ? GridCell{}
                                : slotCell(static_cast<uint8_t>(kMaskSlotsFirst + place));
}

constexpr MenuGrid kItems{kItemColumns, kItemPitch, itemsCell};
constexpr MenuGrid kMasks{kMaskColumns, kMenuCellPitch, masksCell};

} // namespace

uint8_t inventoryItem(uint8_t slot) {
  return guest::function<uint8_t (*)(uint32_t)>(kInventoryGetSlotItem)(slot);
}

GridCell inventoryCell(uint32_t column, uint32_t row) {
  return column < kItemColumns ? itemsCell(column, row) : GridCell{};
}

uint32_t itemTabColumns(MenuTab tab) {
  return tab == MenuTab::Masks ? kMaskColumns : kItemColumns;
}

GridCell itemTabCell(MenuTab tab, uint32_t column, uint32_t row) {
  return (tab == MenuTab::Masks ? kMasks : kItems).cell(column, row);
}

bool clickGrid(const MenuGrid &grid, uint32_t &column, uint32_t &row) {
  MenuPoint at{};
  if (!menuPress(at) || at.x < kMenuGridLeft || at.y < kMenuGridTop) {
    return false;
  }
  column = static_cast<uint32_t>((at.x - kMenuGridLeft) / grid.pitch);
  row = static_cast<uint32_t>((at.y - kMenuGridTop) / grid.pitch);
  if (column >= grid.columns || row >= kMenuGridRows) {
    return false;
  }
  takeMenuPress();
  return true;
}

bool itemTaken() {
  return taken;
}

void dropItem() {
  taken = false;
}

void updateItemMenu(uint8_t *play, MenuTab tab, uintptr_t screen) {
  const MenuGrid &grid = tab == MenuTab::Masks ? kMasks : kItems;
  auto *itemScreen = reinterpret_cast<uint8_t *>(screen);
  if (uint32_t column = 0, row = 0; clickGrid(grid, column, row)) {
    taken = false;
    guest::write(itemScreen, kItemScreenCursorColumn, static_cast<int8_t>(column));
    guest::write(itemScreen, kItemScreenCursorRow, static_cast<int8_t>(row));
  }
  const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed);
  uint32_t kept = kButtonL | kButtonR;
  if (taken) {
    taken = (pressed & (kButtonA | kButtonB)) == 0;
  } else {
    kept |= kButtonB | kPadMenuUp | kPadMenuDown | kPadMenuLeft | kPadMenuRight;
    const auto column =
        static_cast<uint32_t>(guest::read<int8_t>(itemScreen, kItemScreenCursorColumn));
    const auto row = static_cast<uint32_t>(guest::read<int8_t>(itemScreen, kItemScreenCursorRow));
    taken = (pressed & kButtonA) != 0 && column < grid.columns &&
            grid.cell(column, row).item != kItemIconNone;
  }
  constexpr uint32_t kFields[] = {kPlayInputPressed, kPlayInputPressed2};
  for (const uint32_t field : kFields) {
    guest::write(play, field, guest::read<uint32_t>(play, field) & kept);
  }
}

// The game's ItemScreen_Update and ItemScreen_StepColumn, from hooks.s.
void updateItemScreenGame(void *screen, void *context);
void stepItemColumnGame(void *screen, void *input, int32_t step, int32_t first, int32_t last);

namespace {
using StepFn = void (*)(void *screen, void *input, int32_t step, int32_t first, int32_t last);
using ShowTextFn = void (*)(void *screen, void *input);

struct GridPlace {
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
bool cellAt(uintptr_t screen, const MenuPoint &at, GridPlace &found) {
  const uint32_t columns = screen == kMasksUiScreen ? kMaskColumns : kItemColumns;
  const float reach = (cellMiddle(screen, 1).x - cellMiddle(screen, 0).x) / 2.0F;
  for (uint32_t row = 0; row < kMenuGridRows; ++row) {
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
  GridPlace cell{};
  if (singleScreenMenus() || !browsing(at) || !menuPress(press) || !cellAt(at, press, cell)) {
    return;
  }
  takeMenuPress();
  stepItemColumnGame(screen, input, cell.column - guest::read<int8_t>(at + kItemScreenCursorColumn),
                     0, guest::read<uint8_t>(at + kItemScreenButtonColumn));
  guest::function<StepFn>(kItemScreenStepRow)(
      screen, input, cell.row - guest::read<int8_t>(at + kItemScreenCursorRow), 0,
      kMenuGridRows - 1);
  guest::function<ShowTextFn>(kItemScreenShowText)(screen, input);
}

// Inside ItemScreen_Update, whose Left and Right are the only steps made under it; the step's
// other two callers (0x5BC8F8 and 0x5BDA24's functions) run outside it.
bool inItemUpdate = false;
} // namespace

bool itemScreenTakes(const MenuPoint &at) {
  const auto screen = guest::read<uintptr_t>(kUiScreenContext + kUiActiveScreen);
  GridPlace cell{};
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

uint8_t drawItemGrid(MenuCanvas &canvas, const MenuGrid &grid, uint32_t cursorColumn,
                     uint32_t cursorRow, bool taken) {
  const float size = grid.pitch - (kMenuCellPitch - kAtlasCell.width);
  const float scale = size / kAtlasCell.width;
  uint8_t chosen = kItemIconNone;
  for (uint32_t row = 0; row < kMenuGridRows; ++row) {
    for (uint32_t column = 0; column < grid.columns; ++column) {
      const float left = kMenuGridLeft + grid.pitch * static_cast<float>(column);
      const float top = kMenuGridTop + grid.pitch * static_cast<float>(row);
      const GridCell cell = grid.cell(column, row);
      const bool selected = row == cursorRow && column == cursorColumn;
      drawMenuCell(canvas, left, top, size, cell.item != kItemIconNone, selected);
      if (cell.item != kItemIconNone) {
        canvas.item(cell.item, left + size / 2.0F, top + size / 2.0F,
                    kMenuCellIcon * scale * (selected && taken ? kTakenGrow : 1.0F), cell.count);
      }
      chosen = selected ? cell.item : chosen;
    }
  }
  return chosen;
}

void drawItemDetail(MenuCanvas &canvas, uint8_t frame, uint8_t text) {
  canvas.piece(kAtlasCellBig, kMenuDetailLeft, kMenuDetailTop);
  canvas.icon(frame, kMenuDetailLeft + kAtlasCellBig.width / 2.0F,
              kMenuDetailTop + kAtlasCellBig.height / 2.0F, kBigIcon);
  canvas.text(name, kMenuTextItemName + text, kNameLeft, kNameMiddle, Align::Left, kNameSize,
              Ink::Dark);
  canvas.text(description, kMenuTextItemDescription + text, kMenuDetailLeft, kDescriptionTop,
              Align::Left, kDescriptionSize, Ink::Dark);
}

void drawItemDetail(MenuCanvas &canvas, uint8_t item) {
  drawItemDetail(canvas, itemIconFrame(item), item);
  if (AmmoLine line{}; ammoLine(item, line)) {
    // The three magic arrows have no count of their own.
    drawDetailCount(canvas, line.label, ammo(line.upgrade == kUpgradeQuiver ? kItemBow : item),
                    line.upgrade == kNoUpgrade ? 0 : capacity(line.upgrade));
  } else if (transformation(item)) {
    canvas.text(ammoLabel, kMenuTextTransformation, kNameLeft, kAmmoMiddle, Align::Left, kAmmoSize,
                Ink::Faded);
  }
}

void drawDetailCount(MenuCanvas &canvas, int32_t label, uint32_t count, uint32_t capacity) {
  const float width =
      canvas.text(ammoLabel, label, kNameLeft, kAmmoMiddle, Align::Left, kAmmoSize, Ink::Faded);
  drawMenuCount(canvas, count, capacity, kNameLeft + width + kAmmoGap, kAmmoMiddle, kAmmoDigits);
}

void drawItemMenu(void *manager, MenuTab tab, uintptr_t screen) {
  const bool masks = tab == MenuTab::Masks;
  const MenuGrid &grid = masks ? kMasks : kItems;
  const auto column = static_cast<uint32_t>(guest::read<int8_t>(screen + kItemScreenCursorColumn));
  const auto row = static_cast<uint32_t>(guest::read<int8_t>(screen + kItemScreenCursorRow));
  const bool takeable = column < grid.columns && grid.cell(column, row).item != kItemIconNone;
  MenuCanvas &canvas = beginAssignMenu(manager, tab, taken, takeable, nullptr);
  const uint8_t chosen = drawItemGrid(canvas, grid, column, row, taken);
  drawMenuRule(canvas);
  if (masks) {
    canvas.text(gridNote, kMenuTextTransformationRow, kGridNoteLeft, kGridNoteMiddle, Align::Left,
                kGridNoteSize, Ink::Faded);
  }
  if (chosen != kItemIconNone) {
    drawItemDetail(canvas, chosen);
  }
  drawMenuSlots(canvas, kMenuDetailLeft, kSlotsTop, chosen, 0);
}

} // namespace z3dmods::mm3d
