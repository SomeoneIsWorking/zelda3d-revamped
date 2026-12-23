// The single-screen menus' tabs (pause_menu.hpp), each drawn from the game's own state (decomp
// docs/pause.md): Items from the item screen's grid nodes and cursor, which the game's update
// (item_grid.cpp) still moves; Gear and Quest from the gear screen's cells as GearMenu_CellOwned
// reads them, with our cursor and GearMenu_Equip on A; Songs from the quest items' learned songs.
// Each tab shows the cursor's item large, its name and its description from the game's own
// message (menu_text.toml splits it), and the tabs that assign show the slots.
#include "../common/song_sequence.hpp"
#include "../common/guest.hpp"
#include "item_grid.hpp"
#include "item_menu_nodes.hpp"
#include "menu_layout.hpp"
#include "pause_menu.hpp"
#include "slot_link.hpp"
#include "song_player.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

using CellOwnedFn = uint32_t (*)(int32_t cell);
using EquipFn = void (*)(int32_t kind, int32_t index);

// GearMenu.state while an equip's icon flies (decomp docs/pause.md).
inline constexpr int32_t kGearMenuFlight = 3;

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
// A count on its cell's bottom right corner.
inline constexpr float kCellCountScale = 0.8F;
// The words' right edge, the footer's prompts' (pause_menu.cpp kFooterRight), and their room down
// to the slots' label, a little above it: the game's descriptions are broken for its own box, the
// French and Spanish ones wider than the panel.
inline constexpr float kWordsRight = 386.0F;
inline constexpr float kWordsAboveSlots = 2.0F;
inline constexpr Panel kItemsPanel = {184.0F, 150.0F};
inline constexpr Panel kGearPanel = {184.0F, 150.0F};
inline constexpr Panel kSongsPanel = {232.0F, 150.0F};
// The rule between a tab's cells and its panel, this far left of the panel.
inline constexpr float kRuleGap = 9.0F;
inline constexpr float kRuleTop = 34.0F;
inline constexpr float kRuleHeight = 180.0F;
// A dot at an equipped cell's top right.
inline constexpr float kEquippedInset = 2.0F;

// The gear screen's tabs' cells: each one's gear cell (GEAR_MENU_CELL_*) and top left.
struct GearCell {
  int8_t cell;
  float x;
  float y;
};
// Gear: the swords, shields and tunics a row each, the upgrades below.
inline constexpr float kGearLeft = 12.0F;
// The app's stylus spans the top screen's middle 320 columns (app/src/game_screens.cpp
// screenTouch) and stops at their edges: a click left of them reads as this column, which is
// between a tab's first cells and its second.
inline constexpr float kStylusLeft = (kTopWidth - kTouchWidth) / 2.0F;
static_assert(kStylusLeft >= kGearLeft + kAtlasCell.width &&
              kStylusLeft < kGearLeft + kMenuCellPitch);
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
inline constexpr float kStonesLabel = 118.0F;
inline constexpr float kStonesTop = 128.0F;
inline constexpr float kTreasuresTop = 170.0F;
inline constexpr GearCell kQuestCells[] = {
    {9, kGearLeft, kMedallionsTop},
    {10, kGearLeft + kMenuCellPitch, kMedallionsTop},
    {11, kGearLeft + 2 * kMenuCellPitch, kMedallionsTop},
    {12, kGearLeft, kMedallionsTop + kMenuCellPitch},
    {13, kGearLeft + kMenuCellPitch, kMedallionsTop + kMenuCellPitch},
    {14, kGearLeft + 2 * kMenuCellPitch, kMedallionsTop + kMenuCellPitch},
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

// The Songs tab: the list's rows, each a song's name and its notes, the cursor's lit, and the
// cursor's song on the right, its notes on the staff by pitch.
inline constexpr int32_t kSongRows = 12;
inline constexpr float kListLeft = 10.0F;
inline constexpr float kListTop = 38.0F;
inline constexpr float kListWidth = 206.0F;
inline constexpr float kRowPitch = 14.5F;
inline constexpr float kRowHeight = 14.0F;
inline constexpr float kRowTextSize = 12.0F;
inline constexpr float kDotInset = 6.0F;
inline constexpr float kRowTextInset = 16.0F;
inline constexpr float kStaffTop = 62.0F;
inline constexpr float kStaffNotesLeft = 14.0F;
inline constexpr float kStaffNotePitch = 17.0F;
inline constexpr float kNotesSize = 10.0F;
inline constexpr float kListNotesLeft = 132.0F;
inline constexpr float kListNotesGap = 4.0F;
inline constexpr float kListNotesSize = 9.5F;
inline constexpr float kSongWordsTop = 108.0F;

// The cursors of the gear screen's tabs, kept while the pause menus are.
struct Cursors {
  int32_t gear = 0;
  int32_t quest = 0;
  int32_t song = 0;
  // The Songs tab's song taken with A, for a slot's button to assign.
  bool songTaken = false;
};
constinit Cursors cursors;

// An equip's icon flying from its cell to the panel's big cell, as the game's own flies to its
// button while GearMenu.state is 3 and 4: the cell and how far along it is, in frames.
struct EquipFlight {
  int32_t cell = -1;
  int32_t frame = 0;
};
constinit EquipFlight flight;
inline constexpr int32_t kFlightFrames = 12;
// The icon swells by this much of its size at the flight's middle.
inline constexpr float kFlightSwell = 0.35F;

// The item being moved on the Items tab: lifted this far up and left of the cursor's cell, this
// size.
inline constexpr float kLift = 5.0F;
inline constexpr float kLiftedIcon = 26.0F;

// The Items tab's ammo: each item's upgrade, its words, and whether the game has its capacity.
struct Ammo {
  uint8_t item;
  int32_t message;
  int32_t upgrade;
};
inline constexpr int32_t kNoUpgrade = -1;
inline constexpr Ammo kAmmo[] = {
    {kItemStick, kMenuTextAmmoCarried, kUpgSticks},
    {kItemNut, kMenuTextAmmoCarried, kUpgNuts},
    {kItemBomb, kMenuTextAmmoBombBag, kUpgBombBag},
    {kItemBow, kMenuTextAmmoQuiver, kUpgQuiver},
    {kItemSlingshot, kMenuTextAmmoBulletBag, kUpgBulletBag},
    {kItemBombchu, kMenuTextAmmoCarried, kNoUpgrade},
    {kItemBean, kMenuTextAmmoCarried, kNoUpgrade},
};
// gUpgradeCapacities: four levels an upgrade.
inline constexpr uint32_t kUpgradeLevels = 4;
// The ammo of the inventory's first sixteen slots (Inventory.ammo).
inline constexpr uint8_t kAmmoSlots = 16;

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

float wordsHeight(const Panel &panel, float firstMiddle) {
  return panel.slotsTop - kWordsAboveSlots - (firstMiddle - kWordsSize / 2.0F);
}

void drawPanelRule(MenuCanvas &canvas, const Panel &panel) {
  constexpr float kRule = 1.0F;
  canvas.piece(kAtlasRule, panel.left - kRuleGap, kRuleTop, kRule, kRuleHeight);
}

// The cursor's item large in the big cell at the panel's top left, its name beside it.
void drawPanelPieces(MenuCanvas &canvas, const Panel &panel) {
  drawPanelRule(canvas, panel);
  canvas.piece(kAtlasCellBig, panel.left, kPanelTop);
}

void drawPanelItem(MenuCanvas &canvas, const Panel &panel, uint8_t item) {
  if (item != kItemNone) {
    canvas.item(item, panel.left + kAtlasCellBig.width / 2.0F,
                kPanelTop + kAtlasCellBig.height / 2.0F, kBigIcon);
  }
}

void drawPanelText(MenuCanvas &canvas, const Panel &panel, uint8_t item) {
  if (item == kItemNone) {
    return;
  }
  // Up to two lines about the same middle, smaller only past that.
  const float nameLeft = panel.left + kAtlasCellBig.width + kNameGap;
  canvas.wrappedText(kMenuTextItemName + item, nameLeft, kNameMiddle, kWordsRight - nameLeft,
                     2.0F * kNameSize, kNameSize, Ink::Dark, true);
  canvas.wrappedText(kMenuTextItemDescription + item, panel.left, kWordsTop,
                     kWordsRight - panel.left, wordsHeight(panel, kWordsTop), kWordsSize,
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
                  kCellIcon);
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

// The equip's icon on its way from its cell to the big cell, swelling at the middle; a frame a
// draw.
void drawFlight(MenuCanvas &canvas) {
  const GearCell *from = nullptr;
  for (const GearCell &each : kGearCells) {
    if (each.cell == flight.cell) {
      from = &each;
    }
  }
  if (from == nullptr || flight.frame > kFlightFrames) {
    flight.cell = -1;
    return;
  }
  const float t = static_cast<float>(flight.frame) / static_cast<float>(kFlightFrames);
  const float startX = from->x + kAtlasCell.width / 2.0F;
  const float startY = from->y + kAtlasCell.height / 2.0F;
  const float endX = kGearPanel.left + kAtlasCellBig.width / 2.0F;
  const float endY = kPanelTop + kAtlasCellBig.height / 2.0F;
  const float size = kCellIcon + (kBigIcon - kCellIcon) * t;
  const float swell = 1.0F + kFlightSwell * 4.0F * t * (1.0F - t);
  canvas.item(cellItem(flight.cell), startX + (endX - startX) * t, startY + (endY - startY) * t,
              size * swell);
  ++flight.frame;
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
  drawPanelItem(canvas, kGearPanel, item);
  drawCellItems(canvas, cells, count);
  if (!quest && flight.cell >= 0) {
    drawFlight(canvas);
  }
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

// The song's notes on the staff, a line a pitch from the lowest at its foot.
void drawStaffNotes(MenuCanvas &canvas, int32_t song) {
  const uint8_t *notes = songNotes(static_cast<uint8_t>(song));
  constexpr float kBottom =
      kStaffTop + kMenuStaffTop + kMenuStaffGap * static_cast<float>(kSongNotes - 1);
  for (uint32_t i = 0; i < notes[0]; ++i) {
    const uint8_t note = notes[1 + i];
    canvas.text(kMenuTextSongNotesPitch + note,
                kSongsPanel.left + kStaffNotesLeft + kStaffNotePitch * static_cast<float>(i),
                kBottom - kMenuStaffGap * static_cast<float>(note), Align::Centre, kNotesSize,
                Ink::Dark);
  }
}

void drawSongsTab(MenuCanvas &canvas) {
  const int32_t row = cursors.song;
  const int32_t song = rowSong(row);
  const bool learned = songLearned(song);
  drawPanelRule(canvas, kSongsPanel);
  canvas.piece(kAtlasRowOn, kListLeft, kListTop + kRowPitch * static_cast<float>(row), kListWidth,
               kRowHeight);
  for (int32_t i = 0; i < kSongRows; ++i) {
    const float top = kListTop + kRowPitch * static_cast<float>(i);
    canvas.piece(songLearned(rowSong(i)) ? kAtlasDotOn : kAtlasDotOff, kListLeft + kDotInset,
                 top + (kRowHeight - kAtlasDotOn.height) / 2.0F);
  }
  canvas.piece(kAtlasStaff, kSongsPanel.left, kStaffTop);
  for (int32_t i = 0; i < kSongRows; ++i) {
    const float middle = kListTop + kRowPitch * static_cast<float>(i) + kRowHeight / 2.0F;
    const bool known = songLearned(rowSong(i));
    // Smaller where a language's name would reach the notes.
    constexpr float kNameLeft = kListLeft + kRowTextInset;
    canvas.wrappedText(known ? kMenuTextSongName + i : kMenuTextUnknown, kNameLeft, middle,
                       kListNotesLeft - kListNotesGap - kNameLeft, kRowHeight, kRowTextSize,
                       known ? Ink::Dark : Ink::Faded, true);
  }
  // The words, then all the notes' icons: a layout a kind, and twelve songs' notes take two of the
  // icons' three.
  if (learned) {
    canvas.text(kMenuTextSongName + row, kSongsPanel.left, kNameMiddle - 4.0F, Align::Left,
                kNameSize, Ink::Dark);
    canvas.wrappedText(kMenuTextSongDoes + row, kSongsPanel.left, kSongWordsTop,
                       kWordsRight - kSongsPanel.left, wordsHeight(kSongsPanel, kSongWordsTop),
                       kWordsSize, Ink::Dark);
  }
  for (int32_t i = 0; i < kSongRows; ++i) {
    if (songLearned(rowSong(i))) {
      canvas.text(kMenuTextSongNotes + i, kListNotesLeft,
                  kListTop + kRowPitch * static_cast<float>(i) + kRowHeight / 2.0F, Align::Left,
                  kListNotesSize, Ink::Dark);
    }
  }
  if (learned) {
    drawStaffNotes(canvas, song);
  }
  drawMenuSlots(canvas, kSongsPanel.left, kSongsPanel.slotsTop, kItemNone, learned ? song : -1);
}

// The slot holding the song a row shows, or -1: the Songs tab plays a song through its slot.
int32_t songSlot(int32_t row) {
  const int32_t song = rowSong(row);
  if (!songLearned(song)) {
    return -1;
  }
  const volatile SlotLink &link = slotLink();
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    if (static_cast<int32_t>(link.songs[slot]) == song + 1) {
      return static_cast<int32_t>(slot);
    }
  }
  return -1;
}

// The cell of `cells` under (x, y), or -1.
int32_t cellAt(const GearCell *cells, int32_t count, float x, float y) {
  for (int32_t i = 0; i < count; ++i) {
    if (x >= cells[i].x && x < cells[i].x + kAtlasCell.width && y >= cells[i].y &&
        y < cells[i].y + kAtlasCell.height) {
      return i;
    }
  }
  return -1;
}

// A click on a cell: the cursor to it, or on the cursor's own, A.
uint32_t clickCell(int32_t &cursor, int32_t clicked, bool acts) {
  if (clicked < 0) {
    return 0;
  }
  if (clicked == cursor) {
    return acts ? kButtonA : 0;
  }
  cursor = clicked;
  playMenuSound(kSfxMenuCursor);
  return 0;
}

float gridLeft(int32_t column) {
  return kGearLeft + kMenuCellPitch * static_cast<float>(column);
}

float gridTop(int32_t row) {
  return kMenuGridTop + kMenuCellPitch * static_cast<float>(row);
}

uint32_t clickItems(float x, float y) {
  for (int32_t row = 0; row < kGridRows; ++row) {
    for (int32_t column = 0; column < kGridColumns; ++column) {
      if (x < gridLeft(column) || x >= gridLeft(column) + kAtlasCell.width || y < gridTop(row) ||
          y >= gridTop(row) + kAtlasCell.height) {
        continue;
      }
      const int32_t node = row * kItemMenuColumns + column;
      const bool moving = itemMovedFrom() >= 0;
      if (node == itemCursorNode() && !moving) {
        return kButtonA;
      }
      placeItemCursorAt(column, row);
      // While an item is being moved, the click drops it there.
      return moving ? kButtonA : 0;
    }
  }
  return 0;
}

// The entry of `item`, held in `slot`, among those with a count; null for one without.
const Ammo *ammoOf(uint8_t item, uint8_t slot) {
  if (slot < kAmmoSlots) {
    for (const Ammo &ammo : kAmmo) {
      if (ammo.item == item) {
        return &ammo;
      }
    }
  }
  return nullptr;
}

uint32_t ammoCount(uint8_t slot) {
  const auto count = guest::read<int8_t>(kSaveContext + kSaveInventory + kInventoryAmmo + slot);
  return count > 0 ? static_cast<uint32_t>(count) : 0;
}

// An item's count on the bottom right corner of its cell at (x, y).
void drawCellCount(MenuCanvas &canvas, uint32_t count, float x, float y) {
  constexpr uint32_t kTwoDigits = 10;
  const bool two = count >= kTwoDigits;
  const AtlasPiece &plate = two ? kAtlasCount2 : kAtlasCount1;
  const float left = x + kAtlasCell.width - plate.width;
  const float top = y + kAtlasCell.height - plate.height;
  canvas.piece(plate, left, top);
  const float digits = kMenuClockDigit * kCellCountScale * (two ? 2.0F : 1.0F);
  drawMenuCount(canvas, count, 0, left + (plate.width - digits) / 2.0F, top + plate.height / 2.0F,
                kCellCountScale);
}

// "Quiver: 20 / 30" under the item's name: its ammo, and its capacity where the game has one.
void drawAmmo(MenuCanvas &canvas, uint8_t item, uint8_t slot) {
  const Ammo *ammo = ammoOf(item, slot);
  if (ammo == nullptr) {
    return;
  }
  const float x = kItemsPanel.left + kAtlasCellBig.width + kNameGap;
  const float width =
      canvas.text(ammo->message, x, kNoteMiddle, Align::Left, kNoteSize, Ink::Faded);
  uint32_t capacity = 0;
  if (ammo->upgrade != kNoUpgrade) {
    const auto upgrades = guest::read<uint32_t>(kSaveContext + kSaveInventory + kInventoryUpgrades);
    const uint32_t level =
        (upgrades & guest::read<uint32_t>(kUpgradeMasks + ammo->upgrade * sizeof(uint32_t))) >>
        guest::read<uint8_t>(kUpgradeShifts + ammo->upgrade);
    capacity = guest::read<uint16_t>(kUpgradeCapacities +
                                     (ammo->upgrade * kUpgradeLevels + level) * sizeof(uint16_t));
  }
  drawMenuCount(canvas, ammoCount(slot), capacity, x + width + kNameGap / 2.0F, kNoteMiddle,
                kCountScale);
}

} // namespace

int32_t songsTabShown() {
  const int32_t song = rowSong(cursors.song);
  return songLearned(song) ? song : -1;
}

uint32_t updateGearTab(MenuTab tab, uint32_t pressed, uint32_t repeated) {
  if (tab == MenuTab::Gear) {
    move(cursors.gear, kGearCells, kGearCount, repeated);
    const int32_t cell = kGearCells[cursors.gear].cell;
    if ((pressed & kButtonA) != 0 && cell < kEquipCells && cellOwned(cell) != 0) {
      guest::function<EquipFn>(kGearMenuEquip)(cell / 3, cell % 3);
      // GearMenu_Equip starts the game's flight when it equips.
      if (guest::read<int32_t>(kGearMenuState) == kGearMenuFlight) {
        flight = {cell, 0};
      }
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
      cursors.songTaken = false;
      playMenuSound(kSfxMenuCursor);
    }
    // A takes a learned song for a slot's button to assign, as on the Items tab, and A again or B
    // puts it back (pause_menu.cpp).
    if ((pressed & kButtonA) != 0 && songLearned(rowSong(cursors.song))) {
      cursors.songTaken = !cursors.songTaken;
      playMenuSound(cursors.songTaken ? kSfxMenuDecide : kSfxMenuCancel);
      return 0;
    }
    // X plays the song: the menus close, and its slot is pressed once play is back, which takes
    // the ocarina out on the slot's button and plays the notes (slot_items.cpp, song_player.cpp).
    if (const int32_t slot = songSlot(cursors.song);
        (pressed & kButtonX) != 0 && slot >= 0 && !cursors.songTaken) {
      pressSlotInPlay(static_cast<uint32_t>(slot));
      playMenuSound(kSfxMenuDecide);
      return kButtonB;
    }
  }
  return 0;
}

int32_t menuSongTaken() {
  return cursors.songTaken && menuSongShown() >= 0 ? menuSongShown() : -1;
}

void dropMenuSong(bool sound) {
  if (cursors.songTaken && sound) {
    playMenuSound(kSfxMenuCancel);
  }
  cursors.songTaken = false;
}

uint32_t clickTab(MenuTab tab, float clickedX, float y) {
  // The stylus's first column is the tab's first cells'.
  const float x = clickedX <= kStylusLeft ? kGearLeft : clickedX;
  if (tab == MenuTab::Items) {
    return clickItems(x, y);
  }
  if (tab == MenuTab::Gear) {
    return clickCell(cursors.gear, cellAt(kGearCells, kGearCount, x, y), true);
  }
  if (tab == MenuTab::Quest) {
    return clickCell(cursors.quest, cellAt(kQuestCells, kQuestCount, x, y), false);
  }
  if (tab == MenuTab::Songs && x >= kListLeft && x < kListLeft + kListWidth && y >= kListTop) {
    const auto row = static_cast<int32_t>((y - kListTop) / kRowPitch);
    return row < kSongRows ? clickCell(cursors.song, row, true) : 0;
  }
  return 0;
}

bool gearCellEquips(int32_t cell) {
  return cell >= 0 && cell < kEquipCells && cellOwned(cell) != 0;
}

size_t gearTabPrompts(MenuTab tab, MenuPrompt *prompts) {
  if (tab == MenuTab::Songs) {
    if (cursors.songTaken) {
      prompts[0] = {kIconMenuA, kMenuTextCancel, kButtonA};
      return 1;
    }
    size_t count = 0;
    if (songLearned(rowSong(cursors.song))) {
      prompts[count++] = {kIconMenuA, kMenuTextTake, kButtonA};
    }
    if (songSlot(cursors.song) >= 0) {
      prompts[count++] = {kIconMenuX, kMenuTextPlay, kButtonX};
    }
    return count;
  }
  if (tab != MenuTab::Gear || !gearCellEquips(kGearCells[cursors.gear].cell)) {
    return 0;
  }
  prompts[0] = {kIconMenuA, kMenuTextEquip, kButtonA};
  return 1;
}

int32_t itemMenuAction() {
  if (itemMovedFrom() >= 0) {
    return kMenuTextPlace;
  }
  const int32_t cursor = itemCursorNode();
  if (cursor < 0 || cursor % kItemMenuColumns >= kGridColumns) {
    return 0;
  }
  const uint8_t slot = itemMenuNodes(linkIsChild())[cursor];
  if (slot == kSlotNone || inventoryItem(slot) == kItemNone) {
    return 0;
  }
  return singleScreenMenus() ? kMenuTextTake : kMenuTextMove;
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
  const bool child = linkIsChild();
  const volatile uint8_t *nodes = itemMenuNodes(child);
  const int32_t cursor = itemCursorNode();
  const int32_t movedFrom = itemMovedFrom();
  auto nodeItem = [&](int32_t node) {
    const uint8_t slot = nodes[node];
    return slot == kSlotNone ? static_cast<uint8_t>(kItemNone) : inventoryItem(slot);
  };
  const bool onGrid = cursor >= 0 && cursor % kItemMenuColumns < kGridColumns;
  // The panel shows the item being moved while one is, else the cursor's.
  const int32_t shownNode = movedFrom >= 0 ? movedFrom : onGrid ? cursor : -1;
  const uint8_t shown = shownNode >= 0 ? nodeItem(shownNode) : static_cast<uint8_t>(kItemNone);
  // A takes the cursor's item; while it is taken A puts it down on the cursor's cell (back on its
  // own, which cancels) and a slot's button assigns it (slot_items.cpp).
  const int32_t action = itemMenuAction();
  const bool back = movedFrom >= 0 && movedFrom == cursor;
  const MenuPrompt taken[] = {kMenuSelect,
                              {kIconMenuA, back ? kMenuTextCancel : kMenuTextPlace, kButtonA}};
  const MenuPrompt prompts[] = {kMenuSelect, {kIconMenuA, action, kButtonA}, kMenuClose};
  const MenuPrompt idle[] = {kMenuSelect, kMenuClose};
  MenuCanvas &menu = movedFrom >= 0
                         ? beginMenu(alpha, MenuTab::Items, kMenuTextAssignHint, taken, 2)
                     : action != 0 ? beginMenu(alpha, MenuTab::Items, 0, prompts, 3)
                                   : beginMenu(alpha, MenuTab::Items, 0, idle, 2);
  drawPanelPieces(menu, kItemsPanel);
  for (int32_t row = 0; row < kGridRows; ++row) {
    for (int32_t column = 0; column < kGridColumns; ++column) {
      const int32_t node = row * kItemMenuColumns + column;
      const bool filled = nodeItem(node) != kItemNone && node != movedFrom;
      menu.piece(filled ? kAtlasCell : kAtlasCellEmpty, gridLeft(column), gridTop(row));
    }
  }
  if (onGrid) {
    menu.piece(kAtlasCursor, gridLeft(cursor % kItemMenuColumns) - kMenuCursorGrow,
               gridTop(cursor / kItemMenuColumns) - kMenuCursorGrow);
  }
  drawPanelItem(menu, kItemsPanel, shown);
  for (int32_t row = 0; row < kGridRows; ++row) {
    for (int32_t column = 0; column < kGridColumns; ++column) {
      const int32_t node = row * kItemMenuColumns + column;
      const uint8_t item = nodeItem(node);
      if (item != kItemNone && node != movedFrom) {
        menu.item(item, gridLeft(column) + kAtlasCell.width / 2.0F,
                  gridTop(row) + kAtlasCell.height / 2.0F, kCellIcon);
      }
    }
  }
  // The item being moved, lifted over the cursor's cell.
  if (movedFrom >= 0 && onGrid) {
    menu.item(shown, gridLeft(cursor % kItemMenuColumns) + kAtlasCell.width / 2.0F - kLift,
              gridTop(cursor / kItemMenuColumns) + kAtlasCell.height / 2.0F - kLift, kLiftedIcon);
  }
  drawPanelText(menu, kItemsPanel, shown);
  if (shownNode >= 0) {
    drawAmmo(menu, shown, nodes[shownNode]);
  }
  // Each item's count, over the items; not on the cell the item being moved is held over.
  for (int32_t row = 0; row < kGridRows; ++row) {
    for (int32_t column = 0; column < kGridColumns; ++column) {
      const int32_t node = row * kItemMenuColumns + column;
      const bool covered = movedFrom >= 0 && (node == movedFrom || node == cursor);
      if (!covered && ammoOf(nodeItem(node), nodes[node]) != nullptr) {
        drawCellCount(menu, ammoCount(nodes[node]), gridLeft(column), gridTop(row));
      }
    }
  }
  drawMenuSlots(menu, kItemsPanel.left, kItemsPanel.slotsTop, shown, -1);
  endMenu();
}

} // namespace z3dmods::oot3d
