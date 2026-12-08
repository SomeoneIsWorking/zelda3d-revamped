// The single-screen menus' tabs (pause_menu.hpp), each drawn from the game's own state (decomp
// docs/pause.md): Items from the item screen's grid nodes and cursor, which the game's update
// (item_grid.cpp) still moves; Gear and Quest from the gear screen's cells as GearMenu_CellOwned
// reads them, with our cursor and GearMenu_Equip on A; Songs from the quest items' learned songs.
// Each tab shows the cursor's item large, its name and its description from the game's own
// message (menu_text.toml splits it), and the tabs that assign show the slots.
#include "../common/guest.hpp"
#include "item_grid.hpp"
#include "item_menu_nodes.hpp"
#include "menu_layout.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

using CellOwnedFn = uint32_t (*)(int32_t cell);
using EquipFn = void (*)(int32_t kind, int32_t index);

// The item grid: five columns of four, the cursor's node from the game.
inline constexpr int32_t kGridRows = kItemMenuRows;
// A cell's item, this much of the cell.
inline constexpr float kCellIcon = 22.0F;
// The panel right of a tab's cells: the cursor's item in the big cell, its name beside it, its
// words below; the slots below those.
struct Panel {
  float left;
  float slotsTop;
};
inline constexpr float kPanelTop = 38.0F;
inline constexpr float kBigIcon = 32.0F;
inline constexpr float kNameGap = 8.0F;
inline constexpr float kNameMiddle = 50.0F;
inline constexpr float kNameSize = 15.0F;
inline constexpr float kNoteMiddle = 68.0F;
inline constexpr float kNoteSize = 12.0F;
inline constexpr float kWordsTop = 96.0F;
inline constexpr float kWordsSize = 12.0F;
inline constexpr float kLabelSize = 10.0F;
inline constexpr float kCountScale = 0.9F;
inline constexpr Panel kItemsPanel = {178.0F, 150.0F};
inline constexpr Panel kGearPanel = {200.0F, 150.0F};
// A dot at an equipped cell's top right.
inline constexpr float kEquippedInset = 2.0F;

// The gear screen's tabs' cells: each one's gear cell (GEAR_MENU_CELL_*) and top left.
struct GearCell {
  int8_t cell;
  float x;
  float y;
};
// Gear: the swords, shields and tunics a row each, the upgrades below.
inline constexpr float kGearLeft = 14.0F;
inline constexpr float kEquipTop = 44.0F;
inline constexpr float kUpgradesLabel = 146.0F;
inline constexpr float kUpgradesTop = 156.0F;
inline constexpr GearCell kGearCells[] = {
    {0, kGearLeft, kEquipTop},
    {1, kGearLeft + kMenuCellPitch, kEquipTop},
    {2, kGearLeft + 2 * kMenuCellPitch, kEquipTop},
    {3, kGearLeft, kEquipTop + kMenuCellPitch},
    {4, kGearLeft + kMenuCellPitch, kEquipTop + kMenuCellPitch},
    {5, kGearLeft + 2 * kMenuCellPitch, kEquipTop + kMenuCellPitch},
    {6, kGearLeft, kEquipTop + 2 * kMenuCellPitch},
    {7, kGearLeft + kMenuCellPitch, kEquipTop + 2 * kMenuCellPitch},
    {8, kGearLeft + 2 * kMenuCellPitch, kEquipTop + 2 * kMenuCellPitch},
    {22, kGearLeft, kUpgradesTop},
    {23, kGearLeft + kMenuCellPitch, kUpgradesTop},
    {24, kGearLeft + 2 * kMenuCellPitch, kUpgradesTop},
    {25, kGearLeft + 3 * kMenuCellPitch, kUpgradesTop},
};
// Quest: the medallions, the stones, then the ocarina, the Stone of Agony, the Gerudo's Card, the
// tokens and the heart pieces.
inline constexpr float kMedallionsLabel = 40.0F;
inline constexpr float kMedallionsTop = 50.0F;
inline constexpr float kStonesLabel = 92.0F;
inline constexpr float kStonesTop = 102.0F;
inline constexpr float kTreasuresTop = 148.0F;
inline constexpr GearCell kQuestCells[] = {
    {9, kGearLeft, kMedallionsTop},
    {10, kGearLeft + kMenuCellPitch, kMedallionsTop},
    {11, kGearLeft + 2 * kMenuCellPitch, kMedallionsTop},
    {12, kGearLeft + 3 * kMenuCellPitch, kMedallionsTop},
    {13, kGearLeft + 4 * kMenuCellPitch, kMedallionsTop},
    {14, kGearLeft + 5 * kMenuCellPitch, kMedallionsTop},
    {15, kGearLeft, kStonesTop},
    {16, kGearLeft + kMenuCellPitch, kStonesTop},
    {17, kGearLeft + 2 * kMenuCellPitch, kStonesTop},
    {18, kGearLeft, kTreasuresTop},
    {19, kGearLeft + kMenuCellPitch, kTreasuresTop},
    {20, kGearLeft + 2 * kMenuCellPitch, kTreasuresTop},
    {21, kGearLeft + 3 * kMenuCellPitch, kTreasuresTop},
    {26, kGearLeft + 4 * kMenuCellPitch, kTreasuresTop},
};
inline constexpr int32_t kGearCount = sizeof(kGearCells) / sizeof(kGearCells[0]);
inline constexpr int32_t kQuestCount = sizeof(kQuestCells) / sizeof(kQuestCells[0]);
// Four pieces make a heart.
inline constexpr uint32_t kPiecesPerHeart = 4;
// The equip cells' count: a kind's three in a row.
inline constexpr int32_t kEquipCells = kGearMenuEquipKinds * 3;

// The Songs tab: the list's rows, the cursor's lit, and the song's staff on the right with its
// notes.
inline constexpr int32_t kSongRows = 12;
inline constexpr float kListLeft = 12.0F;
inline constexpr float kListTop = 38.0F;
inline constexpr float kListWidth = 178.0F;
inline constexpr float kRowPitch = 14.5F;
inline constexpr float kRowHeight = 14.0F;
inline constexpr float kRowTextSize = 12.0F;
inline constexpr float kDotInset = 6.0F;
inline constexpr float kRowTextInset = 16.0F;
inline constexpr float kStaffTop = 62.0F;
inline constexpr float kStaffInset = 5.0F;
inline constexpr float kNotesSize = 14.0F;
inline constexpr float kSongWordsTop = 108.0F;

// The cursors of the gear screen's tabs, kept while the pause menus are.
struct Cursors {
  int32_t gear = 0;
  int32_t quest = 0;
  int32_t song = 0;
};
constinit Cursors cursors;

uint32_t cellOwned(int32_t cell) {
  return guest::function<CellOwnedFn>(kGearMenuCellOwned)(cell);
}

// The item a gear cell shows: its level's for the upgrades, the ocarina owned for the ocarina's,
// none for one not owned.
uint8_t cellItem(int32_t cell) {
  const uint32_t owned = cellOwned(cell);
  if (owned == 0) {
    return kItemNone;
  }
  if ((cell >= kGearMenuCellBag && cell < kGearMenuCellHeartPieces) ||
      cell == kGearMenuCellOcarina) {
    return static_cast<uint8_t>(owned);
  }
  return static_cast<uint8_t>(guest::read<int32_t>(kGearMenuCellItems + cell * sizeof(int32_t)));
}

bool cellEquipped(int32_t cell) {
  if (cell >= kEquipCells) {
    return false;
  }
  return guest::read<int32_t>(kGearMenuEquipped + (cell / 3) * sizeof(int32_t)) == cell % 3;
}

// The nearest cell from `from` in the pad's direction, or `from`.
int32_t step(const GearCell *cells, int32_t count, int32_t from, uint32_t direction) {
  int32_t best = from;
  float bestScore = 0.0F;
  for (int32_t i = 0; i < count; ++i) {
    const float dx = cells[i].x - cells[from].x;
    const float dy = cells[i].y - cells[from].y;
    const float along = direction == kButtonRight  ? dx
                        : direction == kButtonLeft ? -dx
                        : direction == kButtonDown ? dy
                                                   : -dy;
    const float across = direction == kButtonRight || direction == kButtonLeft ? dy : dx;
    if (along <= 0.0F) {
      continue;
    }
    const float score = along + 2.0F * (across < 0.0F ? -across : across);
    if (best == from || score < bestScore) {
      best = i;
      bestScore = score;
    }
  }
  return best;
}

// The pad's direction this frame, repeated while held: one of the four, or 0.
uint32_t direction(uint32_t repeated) {
  constexpr uint32_t kDirections[] = {kButtonUp, kButtonDown, kButtonLeft, kButtonRight};
  for (const uint32_t button : kDirections) {
    if ((repeated & button) != 0) {
      return button;
    }
  }
  return 0;
}

void move(int32_t &cursor, const GearCell *cells, int32_t count, uint32_t repeated) {
  const uint32_t to = direction(repeated);
  if (to == 0) {
    return;
  }
  const int32_t next = step(cells, count, cursor, to);
  if (next != cursor) {
    cursor = next;
    playMenuSound(kSfxMenuCursor);
  }
}

// The song a row shows (slot_items.cpp's numbering, Minuet first): the Lullaby to Storms first.
int32_t rowSong(int32_t row) {
  constexpr int32_t kWarpSongs = 6;
  return row < kWarpSongs ? row + kWarpSongs : row - kWarpSongs;
}

bool songLearned(int32_t song) {
  const auto learned = guest::read<uint32_t>(kSaveContext + kSaveInventory + kInventoryQuestItems);
  return ((learned >> (kQuestSongMinuet + song)) & 1U) != 0;
}

// The cursor's item large in the big cell at the panel's top left, its name beside it.
void drawPanelPieces(MenuCanvas &canvas, const Panel &panel) {
  canvas.piece(kAtlasCellBig, panel.left, kPanelTop);
}

void drawPanelItem(MenuCanvas &canvas, const Panel &panel, uint8_t item, bool count) {
  if (item != kItemNone) {
    canvas.item(item, panel.left + kAtlasCellBig.width / 2.0F,
                kPanelTop + kAtlasCellBig.height / 2.0F, kBigIcon, count);
  }
}

void drawPanelText(MenuCanvas &canvas, const Panel &panel, uint8_t item) {
  if (item == kItemNone) {
    return;
  }
  canvas.text(kMenuTextItemName + item, panel.left + kAtlasCellBig.width + kNameGap, kNameMiddle,
              Align::Left, kNameSize, Ink::Dark);
  canvas.text(kMenuTextItemDescription + item, panel.left, kWordsTop, Align::Left, kWordsSize,
              Ink::Dark);
}

// A tab's cells, the cursor's ringed, their items over them, equipped ones dotted.
void drawCells(MenuCanvas &canvas, const GearCell *cells, int32_t count, int32_t cursor) {
  for (int32_t i = 0; i < count; ++i) {
    canvas.piece(cellOwned(cells[i].cell) != 0 ? kAtlasCell : kAtlasCellEmpty, cells[i].x,
                 cells[i].y);
  }
  canvas.piece(kAtlasCursor, cells[cursor].x - kMenuCursorGrow, cells[cursor].y - kMenuCursorGrow);
  for (int32_t i = 0; i < count; ++i) {
    if (cellEquipped(cells[i].cell)) {
      canvas.piece(kAtlasDotOn, cells[i].x + kAtlasCell.width - kAtlasDotOn.width - kEquippedInset,
                   cells[i].y + kEquippedInset);
    }
  }
}

void drawCellItems(MenuCanvas &canvas, const GearCell *cells, int32_t count) {
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t item = cellItem(cells[i].cell);
    if (item != kItemNone) {
      canvas.item(item, cells[i].x + kAtlasCell.width / 2.0F, cells[i].y + kAtlasCell.height / 2.0F,
                  kCellIcon, false);
    }
  }
}

// What the cursor's cell adds under its name: Equipped, the tokens' count, the heart pieces'.
void drawCellNote(MenuCanvas &canvas, int32_t cell) {
  const float x = kGearPanel.left + kAtlasCellBig.width + kNameGap;
  if (cellEquipped(cell)) {
    canvas.text(kMenuTextEquipped, x, kNoteMiddle, Align::Left, kNoteSize, Ink::Gold);
  } else if (cell == kGearMenuCellToken && cellOwned(cell) != 0) {
    const float width =
        canvas.text(kMenuTextCollected, x, kNoteMiddle, Align::Left, kNoteSize, Ink::Faded);
    drawMenuCount(canvas, guest::read<uint16_t>(kSaveContext + kSaveInventory + kInventoryGsTokens),
                  0, x + width + kNameGap / 2.0F, kNoteMiddle, kCountScale);
  } else if (cell == kGearMenuCellHeartPieces) {
    const float width =
        canvas.text(kMenuTextPieces, x, kNoteMiddle, Align::Left, kNoteSize, Ink::Faded);
    drawMenuCount(canvas, cellOwned(cell) % kPiecesPerHeart, kPiecesPerHeart,
                  x + width + kNameGap / 2.0F, kNoteMiddle, kCountScale);
  }
}

void drawCellTab(MenuCanvas &canvas, const GearCell *cells, int32_t count, int32_t cursor,
                 bool quest) {
  const int32_t cell = cells[cursor].cell;
  // The heart pieces' cell names its piece while none is held, too.
  const uint8_t item =
      cell == kGearMenuCellHeartPieces
          ? static_cast<uint8_t>(guest::read<int32_t>(kGearMenuCellItems + cell * sizeof(int32_t)))
          : cellItem(cell);
  drawPanelPieces(canvas, kGearPanel);
  drawCells(canvas, cells, count, cursor);
  drawPanelItem(canvas, kGearPanel, item, false);
  drawCellItems(canvas, cells, count);
  drawPanelText(canvas, kGearPanel, item);
  if (quest) {
    canvas.text(kMenuTextQuestMedallions, kGearLeft, kMedallionsLabel, Align::Left, kLabelSize,
                Ink::Faded);
    canvas.text(kMenuTextQuestSpirit, kGearLeft, kStonesLabel, Align::Left, kLabelSize, Ink::Faded);
  } else {
    canvas.text(kMenuTextGearUpgrades, kGearLeft, kUpgradesLabel, Align::Left, kLabelSize,
                Ink::Faded);
  }
  drawCellNote(canvas, cell);
}

void drawSongsTab(MenuCanvas &canvas) {
  const int32_t row = cursors.song;
  const int32_t song = rowSong(row);
  const bool learned = songLearned(song);
  canvas.piece(kAtlasRowOn, kListLeft, kListTop + kRowPitch * static_cast<float>(row), kListWidth,
               kRowHeight);
  for (int32_t i = 0; i < kSongRows; ++i) {
    const float top = kListTop + kRowPitch * static_cast<float>(i);
    canvas.piece(songLearned(rowSong(i)) ? kAtlasDotOn : kAtlasDotOff, kListLeft + kDotInset,
                 top + (kRowHeight - kAtlasDotOn.height) / 2.0F);
  }
  canvas.piece(kAtlasStaff, kGearPanel.left + kStaffInset, kStaffTop);
  for (int32_t i = 0; i < kSongRows; ++i) {
    const float middle = kListTop + kRowPitch * static_cast<float>(i) + kRowHeight / 2.0F;
    const bool known = songLearned(rowSong(i));
    canvas.text(known ? kMenuTextSongName + i : kMenuTextUnknown, kListLeft + kRowTextInset, middle,
                Align::Left, kRowTextSize, known ? Ink::Dark : Ink::Faded);
  }
  // The words, then the notes' icons: a layout a kind.
  if (learned) {
    canvas.text(kMenuTextSongName + row, kGearPanel.left, kNameMiddle - 4.0F, Align::Left,
                kNameSize, Ink::Dark);
    canvas.text(kMenuTextSongDoes + row, kGearPanel.left, kSongWordsTop, Align::Left, kWordsSize,
                Ink::Dark);
    canvas.text(kMenuTextSongNotes + row, kGearPanel.left + kStaffInset + kAtlasStaff.width / 2.0F,
                kStaffTop + kAtlasStaff.height / 2.0F, Align::Centre, kNotesSize, Ink::Dark);
  }
  drawMenuSlots(canvas, kGearPanel.left, kGearPanel.slotsTop, kItemNone, learned ? song : -1);
}

} // namespace

int32_t songsTabShown() {
  const int32_t song = rowSong(cursors.song);
  return songLearned(song) ? song : -1;
}

void updateGearTab(MenuTab tab, uint32_t pressed, uint32_t repeated) {
  if (tab == MenuTab::Gear) {
    move(cursors.gear, kGearCells, kGearCount, repeated);
    const int32_t cell = kGearCells[cursors.gear].cell;
    if ((pressed & kButtonA) != 0 && cell < kEquipCells && cellOwned(cell) != 0) {
      guest::function<EquipFn>(kGearMenuEquip)(cell / 3, cell % 3);
    }
  } else if (tab == MenuTab::Quest) {
    move(cursors.quest, kQuestCells, kQuestCount, repeated);
  } else if (tab == MenuTab::Songs) {
    const uint32_t to = direction(repeated);
    const int32_t next = to == kButtonDown ? (cursors.song + 1) % kSongRows
                         : to == kButtonUp ? (cursors.song + kSongRows - 1) % kSongRows
                                           : cursors.song;
    if (next != cursors.song) {
      cursors.song = next;
      playMenuSound(kSfxMenuCursor);
    }
  }
}

bool gearTabPrompt(MenuTab tab, MenuPrompt &prompt) {
  constexpr float kEquipLeft = 270.0F;
  const int32_t cell = kGearCells[cursors.gear].cell;
  if (tab != MenuTab::Gear || cell >= kEquipCells || cellOwned(cell) == 0) {
    return false;
  }
  prompt = {&kAtlasPillA, kEquipLeft, kMenuTextEquip};
  return true;
}

void drawGearTabParts(MenuCanvas &canvas, MenuTab tab) {
  if (tab == MenuTab::Gear) {
    drawCellTab(canvas, kGearCells, kGearCount, cursors.gear, false);
  } else if (tab == MenuTab::Quest) {
    drawCellTab(canvas, kQuestCells, kQuestCount, cursors.quest, true);
  } else {
    drawSongsTab(canvas);
  }
}

void drawItemsTabParts() {
  const float alpha =
      quadAlpha(guest::read<uintptr_t>(kItemMenu + kItemMenuQuads), kItemMenuQuadTabs);
  MenuCanvas &menu = beginMenu(alpha, MenuTab::Items, true, &kMenuClose, 1);
  const bool child = linkIsChild();
  const volatile uint8_t *nodes = itemMenuNodes(child);
  const int32_t cursor = guest::read<int32_t>(kItemMenuCursorNode);
  uint8_t shown = kItemNone;
  auto nodeItem = [&](int32_t node) {
    const uint8_t slot = nodes[node];
    return slot == kSlotNone ? static_cast<uint8_t>(kItemNone) : inventoryItem(slot);
  };
  auto cellLeft = [](int32_t column) {
    return kMenuGridLeft + kMenuCellPitch * static_cast<float>(column);
  };
  auto cellTop = [](int32_t row) {
    return kMenuGridTop + kMenuCellPitch * static_cast<float>(row);
  };
  drawPanelPieces(menu, kItemsPanel);
  for (int32_t row = 0; row < kGridRows; ++row) {
    for (int32_t column = 0; column < kGridColumns; ++column) {
      const int32_t node = row * kItemMenuColumns + column;
      menu.piece(nodeItem(node) != kItemNone ? kAtlasCell : kAtlasCellEmpty, cellLeft(column),
                 cellTop(row));
    }
  }
  if (cursor >= 0 && cursor % kItemMenuColumns < kGridColumns) {
    menu.piece(kAtlasCursor, cellLeft(cursor % kItemMenuColumns) - kMenuCursorGrow,
               cellTop(cursor / kItemMenuColumns) - kMenuCursorGrow);
    shown = nodeItem(cursor);
  }
  drawPanelItem(menu, kItemsPanel, shown, true);
  for (int32_t row = 0; row < kGridRows; ++row) {
    for (int32_t column = 0; column < kGridColumns; ++column) {
      const uint8_t item = nodeItem(row * kItemMenuColumns + column);
      if (item != kItemNone) {
        menu.item(item, cellLeft(column) + kAtlasCell.width / 2.0F,
                  cellTop(row) + kAtlasCell.height / 2.0F, kCellIcon, true);
      }
    }
  }
  drawPanelText(menu, kItemsPanel, shown);
  drawMenuSlots(menu, kItemsPanel.left, kItemsPanel.slotsTop, shown, -1);
  endMenu();
}

} // namespace z3dmods::oot3d
