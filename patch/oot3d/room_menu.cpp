#include "room_menu.hpp"

#include "../common/guest.hpp"
#include "../common/song_sequence.hpp"
#include "game.hpp"
#include "item_grid.hpp"
#include "item_menu_nodes.hpp"
#include "map_sheet.hpp"
#include "menu_state.hpp"
#include "slot_link.hpp"
#include "song_player.hpp"

namespace z3dmods::oot3d {
namespace {

using Parts = RoomParts<MenuCanvas, AtlasPiece>;
inline constexpr Parts kParts{
    Parts::Art{&kAtlasRoomStone,
               {{&kAtlasRoomBevelTl, &kAtlasRoomBevelT, &kAtlasRoomBevelTr},
                {&kAtlasRoomBevelL, nullptr, &kAtlasRoomBevelR},
                {&kAtlasRoomBevelBl, &kAtlasRoomBevelB, &kAtlasRoomBevelBr}},
               &kAtlasRoomShade,
               &kAtlasRoomCorner,
               &kAtlasRoomPicked,
               &kAtlasRoomPointer,
               &kAtlasRoomDigits,
               &kAtlasRoomHeart,
               &kAtlasRoomHeartFull}};

inline constexpr RoomStone kPageStone[kRoomPages] = {
    {{0.17F, 0.31F, 0.50F}, {0.30F, 0.49F, 0.74F}},
    {{0.40F, 0.13F, 0.16F}, {0.62F, 0.22F, 0.24F}},
    {{0.40F, 0.40F, 0.18F}, {0.62F, 0.61F, 0.33F}},
    {{0.12F, 0.34F, 0.22F}, {0.22F, 0.52F, 0.35F}},
};
inline constexpr RoomStone kPlateStone = {{0.30F, 0.33F, 0.46F}, {0.30F, 0.33F, 0.46F}};
inline constexpr int32_t kPageTitle[kRoomPages] = {kMenuTextTabItems, kMenuTextTabMap,
                                                   kMenuTextTabQuest, kMenuTextTabGear};

// The openings the scene shows through, dark: the items' and the equipment's.
inline constexpr RoomArea kItemsOpening = {24.0F, 19.0F, 192.0F, 131.0F};
inline constexpr RoomArea kGearOpening = {42.0F, 19.0F, 186.0F, 131.0F};
inline constexpr RoomArea kMapOpening = {12.0F, 21.0F, 216.0F, 128.0F};
// The overworld's picture across the opening, and the opening closed in to its height.
inline constexpr float kOverworldScale = kMapOpening.width / (kMapShownRight - kMapShownLeft);
inline constexpr float kOverworldHeight = (kMapShownBottom - kMapShownTop) * kOverworldScale;
inline constexpr RoomArea kOverworldOpening = {
    kMapOpening.x, kMapOpening.y + (kMapOpening.height - kOverworldHeight) / 2.0F,
    kMapOpening.width, kOverworldHeight};
// A dungeon's map whole, for five floors reach its foot, and the opening closed in to its width.
// The scene would show through the strip its name lies on and under its paper.
inline constexpr float kDungeonScale = kMapOpening.height / kTouchHeight;
inline constexpr float kDungeonNameFoot = 36.0F;
inline constexpr float kDungeonPaperFoot = 206.0F;
inline constexpr RoomArea kDungeonOpening = {(kRoomPageWidth - kTouchWidth * kDungeonScale) / 2.0F,
                                             kMapOpening.y, kTouchWidth * kDungeonScale,
                                             kMapOpening.height};
inline constexpr RoomStone kDungeonBackStone = {{0.05F, 0.05F, 0.05F}, {0.05F, 0.05F, 0.05F}};
inline constexpr float kItemSide = 28.0F;
inline constexpr float kItemPitch = 32.0F;
inline constexpr float kItemsLeft =
    (kRoomPageWidth - kItemPitch * static_cast<float>(kItemMenuColumns)) / 2.0F + 2.0F;
inline constexpr float kItemsTop = 22.0F;
inline constexpr Tint kCountFew = {0.55F, 1.0F, 0.35F};
inline constexpr Tint kCountNone = {0.6F, 0.6F, 0.6F};
inline constexpr Tint kTokensRed = {1.0F, 0.25F, 0.2F};

// What a page of the gear screen's holds: a gear cell, or a song.
struct RoomCell {
  int8_t cell;
  int8_t song;
  float x;
  float y;
  float side;
};
inline constexpr int8_t kNoCell = -1;
constexpr RoomCell gearCell(int cell, float x, float y, float side) {
  return {static_cast<int8_t>(cell), kNoCell, x, y, side};
}
constexpr RoomCell songCell(int song, float x, float y) {
  return {kNoCell, static_cast<int8_t>(song), x, y, 18.0F};
}

// Equipment: the upgrades down the stone at the left, what is worn at the right, three a kind.
inline constexpr float kWornSide = 32.0F;
inline constexpr float kWornX[] = {120.0F, 156.0F, 192.0F};
inline constexpr float kWornY[] = {25.0F, 68.0F, 111.0F};
inline constexpr RoomCell kEquipmentCells[] = {
    gearCell(0, kWornX[0], kWornY[0], kWornSide), gearCell(1, kWornX[1], kWornY[0], kWornSide),
    gearCell(2, kWornX[2], kWornY[0], kWornSide), gearCell(3, kWornX[0], kWornY[1], kWornSide),
    gearCell(4, kWornX[1], kWornY[1], kWornSide), gearCell(5, kWornX[2], kWornY[1], kWornSide),
    gearCell(6, kWornX[0], kWornY[2], kWornSide), gearCell(7, kWornX[1], kWornY[2], kWornSide),
    gearCell(8, kWornX[2], kWornY[2], kWornSide), gearCell(22, 8.0F, 22.0F, kItemSide),
    gearCell(23, 8.0F, 54.0F, kItemSide),         gearCell(24, 8.0F, 86.0F, kItemSide),
    gearCell(25, 8.0F, 118.0F, kItemSide)};
// What the cursor is on, large, where the N64 game shows Link.
inline constexpr float kShownMiddleX = 80.0F;
inline constexpr float kShownMiddleY = 84.0F;
inline constexpr float kShownSide = 58.0F;

// Quest Status: the medallions round their wheel, the stones under it, the songs in two rows, the
// treasures and the heart.
inline constexpr float kMedal = 24.0F;
inline constexpr float kWheelX = 178.0F;
inline constexpr float kWheelY = 58.0F;
inline constexpr RoomCell kQuestCells[] = {
    gearCell(9, 194.0F, 30.0F, kMedal),
    gearCell(10, 194.0F, 62.0F, kMedal),
    gearCell(11, 166.0F, 80.0F, kMedal),
    gearCell(12, 138.0F, 62.0F, kMedal),
    gearCell(13, 138.0F, 30.0F, kMedal),
    gearCell(14, 166.0F, 12.0F, kMedal),
    gearCell(15, 140.0F, 124.0F, kMedal),
    gearCell(16, 166.0F, 124.0F, kMedal),
    gearCell(17, 192.0F, 124.0F, kMedal),
    gearCell(19, 10.0F, 24.0F, 22.0F),
    gearCell(20, 34.0F, 24.0F, 22.0F),
    gearCell(21, 10.0F, 48.0F, 22.0F),
    gearCell(26, 78.0F, 26.0F, 40.0F),
    songCell(kSongOcarina, 58.0F, 26.0F),
    songCell(6, 14.0F, 78.0F),
    songCell(7, 32.0F, 78.0F),
    songCell(8, 50.0F, 78.0F),
    songCell(9, 68.0F, 78.0F),
    songCell(10, 86.0F, 78.0F),
    songCell(11, 104.0F, 78.0F),
    songCell(0, 14.0F, 100.0F),
    songCell(1, 32.0F, 100.0F),
    songCell(2, 50.0F, 100.0F),
    songCell(3, 68.0F, 100.0F),
    songCell(4, 86.0F, 100.0F),
    songCell(5, 104.0F, 100.0F),
};
// The songs' notes: the warp songs in their temples' colours, the others white.
inline constexpr Tint kSongTints[] = {{0.35F, 0.95F, 0.35F}, {1.0F, 0.35F, 0.25F},
                                      {0.35F, 0.55F, 1.0F},  {1.0F, 0.65F, 0.2F},
                                      {0.85F, 0.4F, 1.0F},   {1.0F, 0.95F, 0.4F}};
inline constexpr int32_t kWarpSongs = sizeof(kSongTints) / sizeof(kSongTints[0]);
inline constexpr Tint kSongUnknown = {0.12F, 0.12F, 0.08F};

struct Cells {
  const RoomCell *cells;
  int32_t count;
};
constexpr Cells cellsOf(RoomPage page) {
  return page == RoomPage::Quest
             ? Cells{kQuestCells, sizeof(kQuestCells) / sizeof(kQuestCells[0])}
             : Cells{kEquipmentCells, sizeof(kEquipmentCells) / sizeof(kEquipmentCells[0])};
}

// The two pages' cursors, kept while the menus are, and whether A took the cursor's song.
struct RoomCursors {
  int32_t equipment = 1;
  int32_t quest = 0;
  bool songTaken = false;
};
constinit RoomCursors cursors;

int32_t &cursorOf(RoomPage page) {
  return page == RoomPage::Quest ? cursors.quest : cursors.equipment;
}

const RoomCell &cursorCell(RoomPage page) {
  return cellsOf(page).cells[cursorOf(page)];
}

inline constexpr float kPlateTextSize = 14.0F;
// The page's name on its head: light over a dark edge, to be read on each of the four stones.
void drawTitle(MenuCanvas &canvas, RoomPage page) {
  const int32_t title = kPageTitle[static_cast<uint8_t>(page)];
  canvas.text(title, kRoomPageWidth / 2.0F + kRoomTitleEdge, kRoomTitleMiddle + kRoomTitleEdge,
              Align::Centre, kRoomTitleSize, Ink::Carved);
  canvas.text(title, kRoomPageWidth / 2.0F, kRoomTitleMiddle, Align::Centre, kRoomTitleSize,
              Ink::White);
}

float itemLeft(int32_t node) {
  return kItemsLeft + kItemPitch * static_cast<float>(node % kItemMenuColumns);
}

float itemTop(int32_t node) {
  return kItemsTop + kItemPitch * static_cast<float>(node / kItemMenuColumns);
}

bool onGrid(int32_t node) {
  return node >= 0;
}

uint8_t nodeItem(int32_t node) {
  const uint8_t slot = itemMenuNodes(linkIsChild())[node];
  return slot == kSlotNone ? static_cast<uint8_t>(kItemNone) : inventoryItem(slot);
}

// The node whose item the page is about: the one being moved, else the cursor's; -1 for none.
int32_t shownNode() {
  const int32_t moved = itemMovedFrom();
  const int32_t cursor = itemCursorNode();
  return moved >= 0 ? moved : onGrid(cursor) ? cursor : -1;
}

bool heldBySlot(uint8_t item) {
  const volatile SlotLink &link = slotLink();
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    if (link.songs[slot] == 0 && link.items[slot] == item) {
      return true;
    }
  }
  return false;
}

template <typename Visit> void eachNode(const Visit &visit) {
  for (int32_t node = 0; node < kItemMenuRows * kItemMenuColumns; ++node) {
    if (onGrid(node)) {
      visit(node, nodeItem(node));
    }
  }
}

void drawItemsPage(MenuCanvas &canvas, bool lit) {
  constexpr float kLift = 5.0F;
  constexpr float kCountDown = 18.0F;
  kParts.page(canvas, kPageStone[static_cast<uint8_t>(RoomPage::Items)], &kItemsOpening);
  kParts.opening(canvas, kItemsOpening);
  const int32_t moved = itemMovedFrom();
  const int32_t cursor = itemCursorNode();
  eachNode([&](int32_t node, uint8_t item) {
    if (item != kItemNone && node != moved && heldBySlot(item)) {
      kParts.picked(canvas, itemLeft(node), itemTop(node), kItemSide);
    }
  });
  eachNode([&](int32_t node, uint8_t item) {
    if (item != kItemNone && node != moved) {
      canvas.item(item, itemLeft(node) + kItemSide / 2.0F, itemTop(node) + kItemSide / 2.0F,
                  kItemSide);
    }
  });
  if (moved >= 0 && onGrid(cursor)) {
    canvas.item(nodeItem(moved), itemLeft(cursor) + kItemSide / 2.0F - kLift,
                itemTop(cursor) + kItemSide / 2.0F - kLift, kItemSide + kLift);
  }
  eachNode([&](int32_t node, uint8_t item) {
    const uint8_t slot = itemMenuNodes(linkIsChild())[node];
    if (node != moved && ammoOf(item, slot) != nullptr) {
      const uint32_t count = ammoCount(slot);
      kParts.count(canvas, count, itemLeft(node) - 1.0F, itemTop(node) + kCountDown,
                   count == 0 ? kCountNone : kCountFew);
    }
  });
  if (lit && onGrid(cursor)) {
    kParts.cursor(canvas, itemLeft(cursor), itemTop(cursor), kItemSide);
  }
  drawTitle(canvas, RoomPage::Items);
}

void drawCellIcons(MenuCanvas &canvas, const Cells &cells) {
  for (int32_t i = 0; i < cells.count; ++i) {
    const RoomCell &at = cells.cells[i];
    const uint8_t item = at.cell == kNoCell || at.cell == kGearMenuCellHeartPieces
                             ? static_cast<uint8_t>(kItemNone)
                             : cellItem(at.cell);
    if (item != kItemNone) {
      canvas.item(item, at.x + at.side / 2.0F, at.y + at.side / 2.0F, at.side);
    }
  }
}

void drawEquipmentPage(MenuCanvas &canvas, bool lit) {
  const Cells cells = cellsOf(RoomPage::Equipment);
  kParts.page(canvas, kPageStone[static_cast<uint8_t>(RoomPage::Equipment)], &kGearOpening);
  kParts.opening(canvas, kGearOpening);
  for (int32_t i = 0; i < cells.count; ++i) {
    const RoomCell &at = cells.cells[i];
    if (cellOwned(at.cell) && cellEquipped(at.cell)) {
      kParts.picked(canvas, at.x, at.y, at.side);
    }
  }
  const RoomCell &cursor = cursorCell(RoomPage::Equipment);
  if (lit) {
    kParts.cursor(canvas, cursor.x, cursor.y, cursor.side);
  }
  drawCellIcons(canvas, cells);
  if (const uint8_t shown = cellNamedItem(cursor.cell); shown != kItemNone) {
    canvas.item(shown, kShownMiddleX, kShownMiddleY, kShownSide);
  }
  drawTitle(canvas, RoomPage::Equipment);
}

// The quarters of the heart that are held, clockwise from the top right.
void drawHeart(MenuCanvas &canvas, const RoomCell &at) {
  constexpr float kOrder[4][2] = {{0.5F, 0.0F}, {0.5F, 0.5F}, {0.0F, 0.5F}, {0.0F, 0.0F}};
  kParts.heart(canvas, at.x, at.y, at.side, cellOwned(at.cell) % kPiecesPerHeart, kOrder);
}

void drawSongNote(MenuCanvas &canvas, const RoomCell &at) {
  const AtlasPiece &note = kAtlasRoomNote;
  const Tint tint = !songLearned(at.song)  ? kSongUnknown
                    : at.song < kWarpSongs ? kSongTints[at.song]
                                           : Tint{};
  canvas.piece(note, at.x + (at.side - note.width) / 2.0F, at.y + (at.side - note.height) / 2.0F,
               note.width, note.height, tint);
}

// The cursor's song on the staff, a line a pitch from the lowest at its foot.
void drawStaffSong(MenuCanvas &canvas, int32_t song) {
  constexpr float kFirst = 20.0F;
  constexpr float kPitch = 12.0F;
  constexpr float kSize = 11.0F;
  constexpr float kFoot = kRoomStaffTop + kRoomStaffGap * static_cast<float>(kSongNotes - 1);
  const uint8_t *notes = songNotes(static_cast<uint8_t>(song));
  for (uint32_t i = 0; i < notes[0]; ++i) {
    const uint8_t note = notes[1 + i];
    canvas.text(kMenuTextSongNotesPitch + note,
                kRoomStaffLeft + kFirst + kPitch * static_cast<float>(i),
                kFoot - kRoomStaffGap * static_cast<float>(note), Align::Centre, kSize, Ink::White);
  }
}

void drawQuestPage(MenuCanvas &canvas, bool lit) {
  constexpr RoomArea kStones = {134.0F, 118.0F, 88.0F, 35.0F};
  constexpr RoomArea kTokens = {8.0F, 47.0F, 58.0F, 24.0F};
  constexpr float kTokensDown = 6.0F;
  const Cells cells = cellsOf(RoomPage::Quest);
  kParts.page(canvas, kPageStone[static_cast<uint8_t>(RoomPage::Quest)], nullptr);
  canvas.piece(kAtlasRoomWheel, kWheelX - kAtlasRoomWheel.width / 2.0F,
               kWheelY - kAtlasRoomWheel.height / 2.0F);
  kParts.bevel(canvas, kStones, true);
  kParts.bevel(canvas, kTokens, true);
  kParts.staff(canvas, kSongNotes);
  for (int32_t i = 0; i < cells.count; ++i) {
    const RoomCell &at = cells.cells[i];
    if (at.song == kSongOcarina) {
      if (songLearned(at.song)) {
        canvas.item(inventoryItem(kSlotOcarina), at.x + at.side / 2.0F, at.y + at.side / 2.0F,
                    at.side);
      }
    } else if (at.song != kNoCell) {
      drawSongNote(canvas, at);
    } else if (at.cell == kGearMenuCellHeartPieces) {
      drawHeart(canvas, at);
    } else if (at.cell == kGearMenuCellToken && cellOwned(at.cell) != 0) {
      kParts.count(canvas,
                   guest::read<uint16_t>(kSaveContext + kSaveInventory + kInventoryGsTokens),
                   at.x + at.side + 3.0F, at.y + kTokensDown, kTokensRed);
    }
  }
  const RoomCell &cursor = cursorCell(RoomPage::Quest);
  if (lit) {
    kParts.cursor(canvas, cursor.x, cursor.y, cursor.side);
  }
  drawCellIcons(canvas, cells);
  drawTitle(canvas, RoomPage::Quest);
  if (cursor.song != kNoCell && cursor.song != kSongOcarina && songLearned(cursor.song)) {
    drawStaffSong(canvas, cursor.song);
  }
}

// The nearest cell from `from` in the pad's direction, or `from`.
int32_t step(const Cells &cells, int32_t from, uint32_t direction) {
  const int across = direction == kButtonLeft ? -1 : direction == kButtonRight ? 1 : 0;
  const int down = direction == kButtonUp ? -1 : 1;
  return nearestRoomCell(cells.cells, cells.count, from, across, across != 0 ? 0 : down);
}

void moveCursor(RoomPage page, int32_t to) {
  int32_t &cursor = cursorOf(page);
  if (to != cursor) {
    cursor = to;
    cursors.songTaken = false;
    playMenuSound(kSfxMenuCursor);
  }
}

} // namespace

ScreenScale roomMapPlacing(bool overworld) {
  // The part of the overworld's picture shown, or of a dungeon's map, across its opening.
  const float scale = overworld ? kOverworldScale : kDungeonScale;
  const float left = overworld ? kOverworldOpening.x - kMapShownLeft * scale : kDungeonOpening.x;
  const float top = overworld ? kOverworldOpening.y - kMapShownTop * scale : kDungeonOpening.y;
  // As a scale about a point, on the page laid flat at the canvas's top left.
  return {scale, scale, (left - kWideMargin) / (1.0F - scale), top / (1.0F - scale)};
}

void drawRoomMapBack(MenuCanvas &canvas) {
  const RoomArea &opening = kDungeonOpening;
  // The game draws the map only while its screen is up: until then the scene shows, dark.
  kParts.darken(canvas, opening);
  const float foot = kDungeonPaperFoot * kDungeonScale;
  kParts.stone(canvas, kDungeonBackStone,
               {opening.x, opening.y, opening.width, kDungeonNameFoot * kDungeonScale}, opening);
  kParts.stone(canvas, kDungeonBackStone,
               {opening.x, opening.y + foot, opening.width, opening.height - foot}, opening);
}

void drawRoomPage(MenuCanvas &canvas, RoomPage page, bool lit) {
  if (page == RoomPage::Items) {
    drawItemsPage(canvas, lit);
  } else if (page == RoomPage::Quest) {
    drawQuestPage(canvas, lit);
  } else if (page == RoomPage::Equipment) {
    drawEquipmentPage(canvas, lit);
  } else {
    const RoomArea &opening = overworldMapShown() ? kOverworldOpening : kDungeonOpening;
    kParts.page(canvas, kPageStone[static_cast<uint8_t>(page)], &opening);
    kParts.bevel(canvas, opening, true);
    drawTitle(canvas, page);
  }
}

void drawRoomPlate(MenuCanvas &canvas, int32_t name) {
  kParts.plate(canvas, kPlateStone);
  if (name != 0) {
    const float room = kRoomPlate.width - 2.0F * kRoomPlateMargin;
    const float width = canvas.width(name, kPlateTextSize);
    canvas.text(name, kRoomPlate.x + kRoomPlate.width / 2.0F,
                kRoomPlate.y + kRoomPlate.height / 2.0F, Align::Centre,
                width > room ? kPlateTextSize * room / width : kPlateTextSize, Ink::White);
  }
}

int32_t roomName(RoomPage page) {
  if (page == RoomPage::Map) {
    return 0;
  }
  if (page != RoomPage::Items) {
    const RoomCell &cursor = cursorCell(page);
    if (cursor.song == kSongOcarina) {
      return songLearned(cursor.song) ? kMenuTextItemName + inventoryItem(kSlotOcarina) : 0;
    }
    if (cursor.song != kNoCell) {
      // The words' rows start with the Lullaby, the songs with the warp songs.
      const int32_t row = (cursor.song + kWarpSongs) % kSongCount;
      return songLearned(cursor.song) ? kMenuTextSongName + row : kMenuTextUnknown;
    }
    const uint8_t words = cellWords(cursor.cell);
    return words == kItemNone ? 0 : kMenuTextItemName + words;
  }
  const uint8_t item = roomItem(page);
  return item == kItemNone ? 0 : kMenuTextItemName + item;
}

void drawRoomPointers(MenuCanvas &canvas) {
  constexpr Tint kGrey = {0.62F, 0.68F, 0.86F};
  kParts.pointers(canvas, kGrey);
  const AtlasPiece &plate = kAtlasRoomPointer;
  const float iconTop = kRoomPointerTop + (plate.height - kRoomPointerIcon) / 2.0F;
  canvas.icon(kIconMenuL, kRoomPointerLeft + kRoomPointerIconIn, iconTop, kRoomPointerIcon);
  canvas.icon(kIconMenuR,
              kParts.pointerRight() + plate.width - kRoomPointerIconIn - kRoomPointerIcon, iconTop,
              kRoomPointerIcon);
}

int roomPointerAt(float x, float y) {
  return kParts.pointerAt(x, y);
}

uint32_t updateRoomPage(RoomPage page, uint32_t pressed, uint32_t repeated) {
  if (const uint32_t to = padDirection(repeated); to != 0) {
    moveCursor(page, step(cellsOf(page), cursorOf(page), to));
  }
  const RoomCell &cursor = cursorCell(page);
  const bool chosen = (pressed & kButtonA) != 0;
  if (page == RoomPage::Equipment) {
    if (chosen && gearCellEquips(cursor.cell)) {
      equipCell(cursor.cell);
    }
    return 0;
  }
  if (cursor.song == kNoCell || !songLearned(cursor.song)) {
    return 0;
  }
  // A takes the song for a slot's button to assign, and puts it back.
  if (chosen) {
    cursors.songTaken = !cursors.songTaken;
    playMenuSound(cursors.songTaken ? kSfxMenuDecide : kSfxMenuCancel);
    return 0;
  }
  // X plays it: the menus close, and its slot is pressed once play is back.
  const int32_t slot = songSlot(cursor.song);
  if ((pressed & kButtonX) != 0 && slot >= 0 && !cursors.songTaken) {
    pressSlotInPlay(static_cast<uint32_t>(slot));
    playMenuSound(kSfxMenuDecide);
    return kButtonB;
  }
  return 0;
}

uint32_t clickRoomPage(RoomPage page, float x, float y) {
  if (page == RoomPage::Items) {
    for (int32_t node = 0; node < kItemMenuRows * kItemMenuColumns; ++node) {
      if (!onGrid(node) || x < itemLeft(node) || x >= itemLeft(node) + kItemSide ||
          y < itemTop(node) || y >= itemTop(node) + kItemSide) {
        continue;
      }
      const bool moving = itemMovedFrom() >= 0;
      if (node == itemCursorNode() && !moving) {
        return kButtonA;
      }
      placeItemCursorAt(node % kItemMenuColumns, node / kItemMenuColumns);
      // While an item is being moved, the click drops it there.
      return moving ? kButtonA : 0;
    }
    return 0;
  }
  if (page == RoomPage::Map) {
    return 0;
  }
  const Cells cells = cellsOf(page);
  for (int32_t i = 0; i < cells.count; ++i) {
    const RoomCell &at = cells.cells[i];
    if (x < at.x || x >= at.x + at.side || y < at.y || y >= at.y + at.side) {
      continue;
    }
    if (i == cursorOf(page)) {
      return at.song != kNoCell || page == RoomPage::Equipment ? kButtonA : 0;
    }
    moveCursor(page, i);
    return 0;
  }
  return 0;
}

size_t roomPagePrompts(RoomPage page, MenuPrompt *prompts) {
  const RoomCell &cursor = cursorCell(page);
  if (page == RoomPage::Equipment) {
    if (!gearCellEquips(cursor.cell)) {
      return 0;
    }
    prompts[0] = {kIconMenuA, kMenuTextEquip, kButtonA};
    return 1;
  }
  if (roomSongTaken() >= 0) {
    prompts[0] = {kIconMenuA, kMenuTextCancel, kButtonA};
    return 1;
  }
  if (roomSong() < 0) {
    return 0;
  }
  size_t count = 0;
  prompts[count++] = {kIconMenuA, kMenuTextTake, kButtonA};
  if (songSlot(cursor.song) >= 0) {
    prompts[count++] = {kIconMenuX, kMenuTextPlay, kButtonX};
  }
  return count;
}

int32_t roomSong() {
  const RoomCell &cursor = cursorCell(RoomPage::Quest);
  return cursor.song != kNoCell && songLearned(cursor.song) ? cursor.song : -1;
}

int32_t roomSongTaken() {
  return cursors.songTaken ? roomSong() : -1;
}

void dropRoomSong() {
  cursors.songTaken = false;
}

uint8_t roomItem(RoomPage page) {
  if (page == RoomPage::Items) {
    const int32_t node = shownNode();
    return node >= 0 ? nodeItem(node) : static_cast<uint8_t>(kItemNone);
  }
  if (page == RoomPage::Map) {
    return kItemNone;
  }
  const RoomCell &cursor = cursorCell(page);
  return cursor.song != kNoCell ? static_cast<uint8_t>(kItemNone) : cellNamedItem(cursor.cell);
}

} // namespace z3dmods::oot3d
