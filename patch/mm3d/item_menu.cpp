// The Items and Masks tabs as the mockups draw them: a grid of six by four at the left, the
// game's cells from SaveData.itemGrid (five a row, the sixth column empty) or maskGrid; right of
// the rule the cursor's item large with its name and description, and the slots under it.
#include "item_menu.hpp"

#include "../common/guest.hpp"
#include "menu_pointer.hpp"
#include "menu_text.hpp"
#include "symbols.hpp"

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
inline constexpr float kDescriptionTop = 86.0F;
inline constexpr float kDescriptionSize = 10.0F;
inline constexpr float kSlotsTop = 140.0F;
inline constexpr MenuPrompt kPrompts[] = {{&kAtlasPillSlot, 262.0F, kMenuTextAssign, 0},
                                          kMenuClose};

// The detail's texts.
constinit MenuText name;
constinit MenuText description{TextRoom::Paragraph};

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

void drawItemMenu(void *manager, MenuTab tab, uintptr_t screen) {
  MenuCanvas &canvas = beginMenu(manager, tab, true, kPrompts, sizeof(kPrompts) / sizeof(kPrompts[0]));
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
  if (chosen != kItemIconNone) {
    canvas.piece(kAtlasCellBig, kDetailLeft, kDetailTop);
    canvas.item(chosen, kDetailLeft + kAtlasCellBig.width / 2.0F,
                kDetailTop + kAtlasCellBig.height / 2.0F, kBigIcon, false);
    canvas.text(name, kMenuTextItemName + chosen, kNameLeft, kNameMiddle, Align::Left, kNameSize,
                Ink::Dark);
    canvas.text(description, kMenuTextItemDescription + chosen, kDetailLeft, kDescriptionTop,
                Align::Left, kDescriptionSize, Ink::Dark);
  }
  drawMenuSlots(canvas, kDetailLeft, kSlotsTop, chosen, 0);
}

} // namespace z3dmods::mm3d
