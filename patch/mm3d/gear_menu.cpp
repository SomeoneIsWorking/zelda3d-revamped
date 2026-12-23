// The Gear tab: four rows of the game's Gear screen's cells at the left, each row named; right of
// the rule the cursor's cell large with its name and description. A cell's icon is the one the game
// gave it, so what the tab shows is what the game's page would.
#include "gear_menu.hpp"

#include "../common/guest.hpp"
#include "item_menu.hpp"
#include "menu_pointer.hpp"
#include "menu_text.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"

namespace z3dmods::mm3d {
namespace {

inline constexpr int32_t kRows = 4;
inline constexpr int32_t kColumns = 6;
inline constexpr uint8_t kNoCell = 0xFF;
inline constexpr uint8_t kRowCells[kRows][kColumns] = {
    {kGearCellSword, kGearCellShield, kGearCellQuiver, kGearCellBombBag, kGearCellWallet,
     kGearCellNotebook},
    {kGearCellOcarina, kGearCellDekuPipes, kGearCellGoronDrums, kGearCellZoraGuitar, kNoCell,
     kGearCellHeartPieces},
    {kGearCellRemains, kGearCellRemains + 1, kGearCellRemains + 2, kGearCellRemains + 3, kNoCell,
     kNoCell},
    {kGearCellEventItem, kGearCellEventItem + 1, kGearCellEventItem + 2, kGearCellEventItem + 3,
     kGearCellPictograph, kGearCellFishingPass}};
inline constexpr int32_t kRowNames[kRows] = {kMenuTextGearCarried, kMenuTextGearInstruments,
                                             kMenuTextGearRemains, kMenuTextGearKept};
inline constexpr float kRowPitch = 44.0F;
inline constexpr float kRowNameMiddle = 38.0F;
inline constexpr float kRowNameSize = 8.0F;
inline constexpr float kRowTop = 45.0F;
// The item messages' first less the messages of the equipment's cells, whose numbers are past
// their icons' items, and the messages of the cells that have one of their own (decomp docs/ui.md
// "Gear").
inline constexpr uint8_t kEquipmentText = 0x37;
inline constexpr uint8_t kWalletText = 0x93;
inline constexpr uint8_t kWalletFrame = 0x57;
inline constexpr uint8_t kRemainsText = 0x98;
inline constexpr uint8_t kNotebookText = 0x96;
inline constexpr uint8_t kInstrumentText = 0x90;
inline constexpr uint8_t kFishingPassText = 0x51;
inline constexpr uint8_t kHeartPiecesText = 0xAA;
inline constexpr uint32_t kHeartPieces = 4;
inline constexpr float kHeartInset = 0.18F;
inline constexpr float kBigHeartInset = 0.14F;
inline constexpr MenuPrompt kPrompts[] = {{kMenuTextButtonA, kMenuTextView, kButtonA}, kMenuClose};
inline constexpr MenuPrompt kPictureClose[] = {kMenuClose};

constinit MenuText rowNames[kRows];
constinit int32_t cursorColumn = 0;
constinit int32_t cursorRow = 0;

const uint8_t *save() {
  return reinterpret_cast<const uint8_t *>(kCommonData) + kCommonSave;
}

uint32_t questItems() {
  return guest::read<uint32_t>(save(), kSaveQuestItems);
}

uint32_t heartPieces() {
  return questItems() >> kQuestHeartPiecesShift;
}

uint8_t frameOf(uint8_t cell) {
  if (cell >= kGearCellHeartPieces) {
    return kItemIconFrameEmpty;
  }
  const auto *button =
      guest::read<const uint8_t *>(kGearUiScreen + kGearScreenCells + cell * sizeof(uint32_t));
  const auto *icon =
      button == nullptr ? nullptr : guest::read<const uint8_t *>(button, kItemIconButtonIcon);
  const auto frame = icon == nullptr
                         ? static_cast<uint8_t>(kItemIconFrameEmpty)
                         : static_cast<uint8_t>(guest::read<int32_t>(icon, kItemIconFrame));
  // The game leaves the wallet's cell empty at the first wallet: here it has the next one's icon.
  return cell == kGearCellWallet && frame == kItemIconFrameEmpty ? kWalletFrame : frame;
}

// The save's wallet, from 0.
uint32_t walletLevel() {
  return (guest::read<uint32_t>(save(), kSaveUpgrades) & kUpgradeWalletMask) >> kUpgradeWalletShift;
}

bool held(uint8_t cell) {
  return cell == kGearCellHeartPieces ? heartPieces() != 0 : frameOf(cell) != kItemIconFrameEmpty;
}

// The cell's item message, from the first (menu_text.toml Item).
uint8_t textOf(uint8_t cell, uint8_t frame) {
  const auto item = [frame] {
    return guest::read<uint8_t>(kItemIconItems + frame);
  };
  if (cell >= kGearCellRemains && cell < kGearCellRemains + 4) {
    return static_cast<uint8_t>(kRemainsText + cell - kGearCellRemains);
  }
  switch (cell) {
  case kGearCellWallet:
    return static_cast<uint8_t>(kWalletText + walletLevel());
  case kGearCellBombBag:
  case kGearCellQuiver:
  case kGearCellSword:
  case kGearCellShield:
    return static_cast<uint8_t>(kEquipmentText + item());
  case kGearCellNotebook:
    return kNotebookText;
  case kGearCellDekuPipes:
  case kGearCellGoronDrums:
  case kGearCellZoraGuitar:
    return static_cast<uint8_t>(kInstrumentText + cell - kGearCellDekuPipes);
  case kGearCellFishingPass:
    return kFishingPassText;
  case kGearCellHeartPieces:
    return kHeartPiecesText;
  default:
    return item();
  }
}

bool pictureShown() {
  const auto *picture = guest::read<const uint8_t *>(kGearUiScreen + kGearScreenPicture);
  const auto *player =
      picture == nullptr ? nullptr : guest::read<const uint8_t *>(picture, kPictogramTransition);
  return player != nullptr &&
         guest::read<uintptr_t>(player, kAnimPlayerAnim) !=
             guest::read<uintptr_t>(picture, kPictogramAnims + sizeof(uint32_t));
}

// The heart with its quarters filled one by one from the top left, `size` across.
void drawHeart(MenuCanvas &canvas, float left, float top, float size, uint32_t pieces) {
  canvas.piece(kAtlasHeartEmpty, left, top, size, size);
  for (uint32_t i = 0; i < pieces && i < kHeartPieces; ++i) {
    // Clockwise: top left, top right, bottom right, bottom left.
    const float x = i == 1 || i == 2 ? 0.5F : 0.0F;
    const float y = i >= 2 ? 0.5F : 0.0F;
    AtlasPiece quarter = kAtlasHeartFull;
    quarter.u += quarter.uWidth * x;
    quarter.v += quarter.vHeight * y;
    quarter.uWidth /= 2.0F;
    quarter.vHeight /= 2.0F;
    canvas.piece(quarter, left + size * x, top + size * y, size / 2.0F, size / 2.0F);
  }
}

void moveCursor(int32_t across, int32_t down) {
  if (across != 0) {
    int32_t column = cursorColumn + across;
    while (column >= 0 && column < kColumns && kRowCells[cursorRow][column] == kNoCell) {
      column += across;
    }
    cursorColumn = column >= 0 && column < kColumns ? column : cursorColumn;
  }
  const int32_t row = cursorRow + down;
  if (down != 0 && row >= 0 && row < kRows) {
    cursorRow = row;
    while (kRowCells[cursorRow][cursorColumn] == kNoCell) {
      --cursorColumn;
    }
  }
}

float rowTop(int32_t row) {
  return kRowTop + kRowPitch * static_cast<float>(row);
}

void click() {
  MenuPoint at{};
  if (!menuPress(at) || at.x < kMenuGridLeft || at.y < kRowTop) {
    return;
  }
  const auto column = static_cast<int32_t>((at.x - kMenuGridLeft) / kMenuCellPitch);
  const auto row = static_cast<int32_t>((at.y - kRowTop) / kRowPitch);
  if (column >= kColumns || row >= kRows || at.y >= rowTop(row) + kAtlasCell.height ||
      kRowCells[row][column] == kNoCell) {
    return;
  }
  takeMenuPress();
  cursorColumn = column;
  cursorRow = row;
}

} // namespace

void updateGearMenu(uint8_t *play) {
  uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed);
  const uint32_t moved = pressed | guest::read<uint32_t>(play, kPlayInputPressed2);
  uint32_t kept = kButtonB | kButtonL | kButtonR;
  if (pictureShown()) {
    // B puts the picture away, as A does, before it closes the menu.
    MenuPoint at{};
    if ((pressed & (kButtonA | kButtonB)) != 0 || menuPress(at)) {
      takeMenuPress();
      pressed = kButtonA;
    }
    kept = kButtonA;
  } else {
    click();
    moveCursor((moved & kPadMenuRight) != 0  ? 1
               : (moved & kPadMenuLeft) != 0 ? -1
                                             : 0,
               (moved & kPadMenuDown) != 0 ? 1
               : (moved & kPadMenuUp) != 0 ? -1
                                           : 0);
    if (kRowCells[cursorRow][cursorColumn] == kGearCellPictograph) {
      kept |= kButtonA;
    }
  }
  guest::write(reinterpret_cast<uint8_t *>(kGearUiScreen), kGearScreenCursorCell,
               kRowCells[cursorRow][cursorColumn]);
  guest::write(play, kPlayInputPressed, pressed & kept);
  guest::write(play, kPlayInputPressed2, guest::read<uint32_t>(play, kPlayInputPressed2) & kept);
}

void drawGearMenu(void *manager) {
  if (pictureShown()) {
    drawPictureFrame(manager, kPictureClose, 1);
    return;
  }
  const uint8_t chosen = kRowCells[cursorRow][cursorColumn];
  const bool viewable =
      chosen == kGearCellPictograph && (questItems() >> kQuestPictograph & 1U) != 0;
  MenuCanvas &canvas =
      beginMenu(manager, MenuTab::Gear, 0, viewable ? kPrompts : &kPrompts[1], viewable ? 2 : 1);
  const float size = kAtlasCell.width;
  for (int32_t row = 0; row < kRows; ++row) {
    canvas.text(rowNames[row], kRowNames[row], kMenuGridLeft,
                kRowNameMiddle + kRowPitch * static_cast<float>(row), Align::Left, kRowNameSize,
                Ink::Faded);
    for (int32_t column = 0; column < kColumns; ++column) {
      const uint8_t cell = kRowCells[row][column];
      if (cell == kNoCell) {
        continue;
      }
      const float left = kMenuGridLeft + kMenuCellPitch * static_cast<float>(column);
      const float top = rowTop(row);
      drawMenuCell(canvas, left, top, size, held(cell), row == cursorRow && column == cursorColumn);
      if (cell == kGearCellHeartPieces) {
        drawHeart(canvas, left + size * kHeartInset, top + size * kHeartInset,
                  size * (1.0F - 2.0F * kHeartInset), heartPieces());
      } else if (held(cell)) {
        canvas.icon(frameOf(cell), left + size / 2.0F, top + size / 2.0F, kMenuCellIcon);
      }
    }
  }
  drawMenuRule(canvas);
  if (!held(chosen) && chosen != kGearCellHeartPieces) {
    return;
  }
  drawItemDetail(canvas, frameOf(chosen), textOf(chosen, frameOf(chosen)));
  if (chosen == kGearCellHeartPieces) {
    const float inset = kAtlasCellBig.width * kBigHeartInset;
    drawHeart(canvas, kMenuDetailLeft + inset, kMenuDetailTop + inset,
              kAtlasCellBig.width - 2.0F * inset, heartPieces());
    drawDetailCount(canvas, kMenuTextAmmoCarried, heartPieces(), kHeartPieces);
  } else if (chosen == kGearCellFishingPass) {
    drawDetailCount(canvas, kMenuTextAmmoCarried,
                    static_cast<uint32_t>(guest::read<int8_t>(save(), kSaveFishingPasses)), 0);
  }
}

} // namespace z3dmods::mm3d
