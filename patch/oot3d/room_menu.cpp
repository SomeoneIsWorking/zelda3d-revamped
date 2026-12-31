#include "room_menu.hpp"

#include "../common/guest.hpp"
#include "../common/menu_frame.hpp"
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

// A page's stone: its colour at the sides and in the middle, over the stone's own grey.
struct Stone {
  Tint side;
  Tint middle;
};
inline constexpr Stone kPageStone[kRoomPages] = {
    {{0.17F, 0.31F, 0.50F}, {0.30F, 0.49F, 0.74F}},
    {{0.40F, 0.13F, 0.16F}, {0.62F, 0.22F, 0.24F}},
    {{0.40F, 0.40F, 0.18F}, {0.62F, 0.61F, 0.33F}},
    {{0.12F, 0.34F, 0.22F}, {0.22F, 0.52F, 0.35F}},
};
inline constexpr Stone kPlateStone = {{0.30F, 0.33F, 0.46F}, {0.30F, 0.33F, 0.46F}};
inline constexpr int32_t kPageTitle[kRoomPages] = {kMenuTextTabItems, kMenuTextTabMap,
                                                   kMenuTextTabQuest, kMenuTextTabGear};

struct Area {
  float x;
  float y;
  float width;
  float height;
};
inline constexpr Area kPage = {0.0F, 0.0F, kRoomPageWidth, kRoomPageHeight};
// The openings the scene shows through, dark: the items' and the equipment's.
inline constexpr Area kItemsOpening = {24.0F, 19.0F, 192.0F, 131.0F};
inline constexpr Area kGearOpening = {42.0F, 19.0F, 186.0F, 131.0F};
inline constexpr Area kMapOpening = {12.0F, 21.0F, 216.0F, 128.0F};
// The overworld's picture across the opening, and the opening closed in to its height.
inline constexpr float kOverworldScale = kMapOpening.width / (kMapShownRight - kMapShownLeft);
inline constexpr float kOverworldHeight = (kMapShownBottom - kMapShownTop) * kOverworldScale;
inline constexpr Area kOverworldOpening = {
    kMapOpening.x, kMapOpening.y + (kMapOpening.height - kOverworldHeight) / 2.0F,
    kMapOpening.width, kOverworldHeight};
inline constexpr float kTitleMiddle = 11.0F;
inline constexpr float kTitleSize = 15.0F;

inline constexpr float kItemSide = 28.0F;
inline constexpr float kItemPitch = 32.0F;
inline constexpr float kItemsLeft =
    (kRoomPageWidth - kItemPitch * static_cast<float>(kGridColumns)) / 2.0F + 2.0F;
inline constexpr float kItemsTop = 22.0F;
// The frame round what is worn or held by a button, this far outside its icon.
inline constexpr float kPickedGrow = 2.0F;
inline constexpr float kCursorGrow = 3.0F;
inline constexpr float kDigitWidth = 7.0F;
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
inline constexpr float kStaffLeft = 14.0F;
inline constexpr float kStaffRight = 128.0F;
inline constexpr float kStaffTop = 124.0F;
inline constexpr float kStaffGap = 5.0F;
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

// The stone plates before the room, in the canvas's pixels.
inline constexpr Area kPlate = {100.0F, 198.0F, 200.0F, 22.0F};
inline constexpr float kPlateTextSize = 14.0F;
inline constexpr float kPointerTop = 112.0F;
inline constexpr float kPointerLeft = 62.0F;
inline constexpr float kPointerRight = kTopWidth - kPointerLeft - kAtlasRoomPointer.width;
inline constexpr float kPointerIcon = 13.0F;

Tint between(const Tint &from, const Tint &to, float part) {
  return {from.red + (to.red - from.red) * part, from.green + (to.green - from.green) * part,
          from.blue + (to.blue - from.blue) * part};
}

// The stone's colour `x` along a part `width` wide.
Tint stoneAt(const Stone &stone, float x, float width) {
  const float off = 2.0F * x / width - 1.0F;
  return between(stone.middle, stone.side, off < 0.0F ? -off : off);
}

float least(float a, float b) {
  return a < b ? a : b;
}

// `area` of a stone part `whole` wide, laid with the tile, which joins itself, from the part's
// corner, and cut in the part's middle, where its colour turns.
void drawStone(MenuCanvas &canvas, const Stone &stone, const Area &area, const Area &whole) {
  const float side = kAtlasRoomStone.width;
  const auto after = [](float at, float step) {
    return (static_cast<float>(static_cast<int32_t>(at / step)) + 1.0F) * step;
  };
  const float right = area.x + area.width - whole.x;
  const float foot = area.y + area.height - whole.y;
  for (float y = area.y - whole.y; y < foot;) {
    const float below = least(after(y, side), foot);
    for (float x = area.x - whole.x; x < right;) {
      float next = least(after(x, side), right);
      if (x < whole.width / 2.0F && next > whole.width / 2.0F) {
        next = whole.width / 2.0F;
      }
      AtlasPiece cut = kAtlasRoomStone;
      cut.u += cut.uWidth * (x - after(x, side) + side) / side;
      cut.v += cut.vHeight * (y - after(y, side) + side) / side;
      cut.uWidth *= (next - x) / side;
      cut.vHeight *= (below - y) / side;
      canvas.piece(cut, whole.x + x, whole.y + y, next - x, below - y,
                   stoneAt(stone, x, whole.width), stoneAt(stone, next, whole.width));
      x = next;
    }
    y = below;
  }
}

// The bevel along the inside of `area`: raised, or sunk, which is the raised one turned round.
void drawBevel(MenuCanvas &canvas, const Area &area, bool sunk) {
  constexpr int kLast = 2;
  const float corner = kAtlasRoomBevelTl.width;
  const float xs[] = {area.x, area.x + corner, area.x + area.width - corner, area.x + area.width};
  const float ys[] = {area.y, area.y + corner, area.y + area.height - corner, area.y + area.height};
  for (int row = 0; row <= kLast; ++row) {
    for (int column = 0; column <= kLast; ++column) {
      const AtlasPiece *slice =
          sunk ? kAtlasRoomBevel[kLast - row][kLast - column] : kAtlasRoomBevel[row][column];
      if (slice == nullptr) {
        continue;
      }
      AtlasPiece turned = *slice;
      if (sunk) {
        turned.u += turned.uWidth;
        turned.v += turned.vHeight;
        turned.uWidth = -turned.uWidth;
        turned.vHeight = -turned.vHeight;
      }
      canvas.piece(turned, xs[column], ys[row], xs[column + 1] - xs[column], ys[row + 1] - ys[row]);
    }
  }
}

// A page's stone round `opening`, or whole where it has none.
void drawPageStone(MenuCanvas &canvas, RoomPage page, const Area *opening) {
  const Stone &stone = kPageStone[static_cast<uint8_t>(page)];
  if (opening == nullptr) {
    drawStone(canvas, stone, kPage, kPage);
  } else {
    const float right = opening->x + opening->width;
    const float foot = opening->y + opening->height;
    drawStone(canvas, stone, {0.0F, 0.0F, kPage.width, opening->y}, kPage);
    drawStone(canvas, stone, {0.0F, foot, kPage.width, kPage.height - foot}, kPage);
    drawStone(canvas, stone, {0.0F, opening->y, opening->x, opening->height}, kPage);
    drawStone(canvas, stone, {right, opening->y, kPage.width - right, opening->height}, kPage);
  }
  drawBevel(canvas, kPage, false);
}

void drawOpening(MenuCanvas &canvas, const Area &opening) {
  canvas.piece(kAtlasRoomShade, opening.x, opening.y, opening.width, opening.height);
  drawBevel(canvas, opening, true);
}

// The page's name, carved into its head.
void drawTitle(MenuCanvas &canvas, RoomPage page) {
  const int32_t title = kPageTitle[static_cast<uint8_t>(page)];
  // The cut's lower edge catches the light.
  constexpr float kEdge = 0.7F;
  canvas.text(title, kPage.width / 2.0F + kEdge, kTitleMiddle + kEdge, Align::Centre, kTitleSize,
              Ink::Paper);
  canvas.text(title, kPage.width / 2.0F, kTitleMiddle, Align::Centre, kTitleSize, Ink::Carved);
}

void drawPicked(MenuCanvas &canvas, float x, float y, float side) {
  const float grown = side + 2.0F * kPickedGrow;
  canvas.piece(kAtlasRoomPicked, x - kPickedGrow, y - kPickedGrow, grown, grown);
}

// The cursor's four corners round a cell.
void drawCursor(MenuCanvas &canvas, float x, float y, float side) {
  const float corner = kAtlasRoomCorner.width;
  for (int index = 0; index < 4; ++index) {
    const bool right = index % 2 != 0;
    const bool low = index >= 2;
    AtlasPiece piece = kAtlasRoomCorner;
    if (right) {
      piece.u += piece.uWidth;
      piece.uWidth = -piece.uWidth;
    }
    if (low) {
      piece.v += piece.vHeight;
      piece.vHeight = -piece.vHeight;
    }
    canvas.piece(piece, right ? x + side + kCursorGrow - corner : x - kCursorGrow,
                 low ? y + side + kCursorGrow - corner : y - kCursorGrow);
  }
}

// `count` in the menu's digits from x, its top at y.
void drawCount(MenuCanvas &canvas, uint32_t count, float x, float y, const Tint &tint) {
  const AtlasPiece *digits[3];
  const size_t used = menuNumberGlyphs(count, kAtlasRoomDigits, digits);
  for (size_t i = 0; i < used; ++i) {
    canvas.piece(*digits[i], x, y, digits[i]->width, digits[i]->height, tint);
    x += kDigitWidth;
  }
}

float itemLeft(int32_t node) {
  return kItemsLeft + kItemPitch * static_cast<float>(node % kItemMenuColumns);
}

float itemTop(int32_t node) {
  return kItemsTop + kItemPitch * static_cast<float>(node / kItemMenuColumns);
}

bool onGrid(int32_t node) {
  return node >= 0 && node % kItemMenuColumns < kGridColumns;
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
  drawPageStone(canvas, RoomPage::Items, &kItemsOpening);
  drawOpening(canvas, kItemsOpening);
  const int32_t moved = itemMovedFrom();
  const int32_t cursor = itemCursorNode();
  eachNode([&](int32_t node, uint8_t item) {
    if (item != kItemNone && node != moved && heldBySlot(item)) {
      drawPicked(canvas, itemLeft(node), itemTop(node), kItemSide);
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
      drawCount(canvas, count, itemLeft(node) - 1.0F, itemTop(node) + kCountDown,
                count == 0 ? kCountNone : kCountFew);
    }
  });
  if (lit && onGrid(cursor)) {
    drawCursor(canvas, itemLeft(cursor), itemTop(cursor), kItemSide);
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
  drawPageStone(canvas, RoomPage::Equipment, &kGearOpening);
  drawOpening(canvas, kGearOpening);
  for (int32_t i = 0; i < cells.count; ++i) {
    const RoomCell &at = cells.cells[i];
    if (cellOwned(at.cell) && cellEquipped(at.cell)) {
      drawPicked(canvas, at.x, at.y, at.side);
    }
  }
  const RoomCell &cursor = cursorCell(RoomPage::Equipment);
  if (lit) {
    drawCursor(canvas, cursor.x, cursor.y, cursor.side);
  }
  drawCellIcons(canvas, cells);
  if (const uint8_t shown = cellNamedItem(cursor.cell); shown != kItemNone) {
    canvas.item(shown, kShownMiddleX, kShownMiddleY, kShownSide);
  }
  drawTitle(canvas, RoomPage::Equipment);
}

// The quarters of the heart that are held, clockwise from the top right.
void drawHeart(MenuCanvas &canvas, const RoomCell &at) {
  constexpr float kPieces[][2] = {{0.5F, 0.0F}, {0.5F, 0.5F}, {0.0F, 0.5F}, {0.0F, 0.0F}};
  canvas.piece(kAtlasRoomHeart, at.x, at.y, at.side, at.side);
  const uint32_t held = cellOwned(at.cell) % kPiecesPerHeart;
  for (uint32_t i = 0; i < held; ++i) {
    AtlasPiece quarter = kAtlasRoomHeartFull;
    quarter.u += quarter.uWidth * kPieces[i][0];
    quarter.v += quarter.vHeight * kPieces[i][1];
    quarter.uWidth /= 2.0F;
    quarter.vHeight /= 2.0F;
    canvas.piece(quarter, at.x + at.side * kPieces[i][0], at.y + at.side * kPieces[i][1],
                 at.side / 2.0F, at.side / 2.0F);
  }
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
  constexpr float kFoot = kStaffTop + kStaffGap * static_cast<float>(kSongNotes - 1);
  const uint8_t *notes = songNotes(static_cast<uint8_t>(song));
  for (uint32_t i = 0; i < notes[0]; ++i) {
    const uint8_t note = notes[1 + i];
    canvas.text(kMenuTextSongNotesPitch + note,
                kStaffLeft + kFirst + kPitch * static_cast<float>(i),
                kFoot - kStaffGap * static_cast<float>(note), Align::Centre, kSize, Ink::White);
  }
}

void drawQuestPage(MenuCanvas &canvas, bool lit) {
  constexpr float kGrooveDown = 0.7F;
  constexpr Area kStones = {134.0F, 118.0F, 88.0F, 35.0F};
  constexpr Area kTokens = {8.0F, 47.0F, 58.0F, 24.0F};
  constexpr float kTokensDown = 6.0F;
  const Cells cells = cellsOf(RoomPage::Quest);
  drawPageStone(canvas, RoomPage::Quest, nullptr);
  canvas.piece(kAtlasRoomWheel, kWheelX - kAtlasRoomWheel.width / 2.0F,
               kWheelY - kAtlasRoomWheel.height / 2.0F);
  drawBevel(canvas, kStones, true);
  drawBevel(canvas, kTokens, true);
  for (uint32_t line = 0; line < kSongNotes; ++line) {
    const float y = kStaffTop + kStaffGap * static_cast<float>(line);
    canvas.piece(kAtlasRoomShade, kStaffLeft, y, kStaffRight - kStaffLeft, kGrooveDown);
  }
  for (int32_t i = 0; i < cells.count; ++i) {
    const RoomCell &at = cells.cells[i];
    if (at.song != kNoCell) {
      drawSongNote(canvas, at);
    } else if (at.cell == kGearMenuCellHeartPieces) {
      drawHeart(canvas, at);
    } else if (at.cell == kGearMenuCellToken && cellOwned(at.cell) != 0) {
      drawCount(canvas, guest::read<uint16_t>(kSaveContext + kSaveInventory + kInventoryGsTokens),
                at.x + at.side + 3.0F, at.y + kTokensDown, kTokensRed);
    }
  }
  const RoomCell &cursor = cursorCell(RoomPage::Quest);
  if (lit) {
    drawCursor(canvas, cursor.x, cursor.y, cursor.side);
  }
  drawCellIcons(canvas, cells);
  drawTitle(canvas, RoomPage::Quest);
  if (cursor.song != kNoCell && songLearned(cursor.song)) {
    drawStaffSong(canvas, cursor.song);
  }
}

// The nearest cell from `from` in the pad's direction, or `from`.
int32_t step(const Cells &cells, int32_t from, uint32_t direction) {
  const auto middleX = [&](int32_t at) {
    return cells.cells[at].x + cells.cells[at].side / 2.0F;
  };
  const auto middleY = [&](int32_t at) {
    return cells.cells[at].y + cells.cells[at].side / 2.0F;
  };
  const bool level = direction == kButtonLeft || direction == kButtonRight;
  const float way = direction == kButtonLeft || direction == kButtonUp ? -1.0F : 1.0F;
  int32_t best = from;
  float bestScore = 0.0F;
  for (int32_t i = 0; i < cells.count; ++i) {
    const float dx = middleX(i) - middleX(from);
    const float dy = middleY(i) - middleY(from);
    const float along = (level ? dx : dy) * way;
    const float across = level ? dy : dx;
    if (along <= 1.0F) {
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
  // The part of the overworld's picture shown, as wide as the opening; a dungeon's 240 rows as
  // high as it.
  const float scale = overworld ? kOverworldScale : kMapOpening.height / kTouchHeight;
  const float left = overworld ? kOverworldOpening.x - kMapShownLeft * scale
                               : (kRoomPageWidth - kTouchWidth * scale) / 2.0F;
  const float top = overworld ? kOverworldOpening.y - kMapShownTop * scale : kMapOpening.y;
  // As a scale about a point, on the page laid flat at the canvas's top left.
  return {scale, scale, (left - kWideMargin) / (1.0F - scale), top / (1.0F - scale)};
}

void drawRoomPage(MenuCanvas &canvas, RoomPage page, bool lit) {
  if (page == RoomPage::Items) {
    drawItemsPage(canvas, lit);
  } else if (page == RoomPage::Quest) {
    drawQuestPage(canvas, lit);
  } else if (page == RoomPage::Equipment) {
    drawEquipmentPage(canvas, lit);
  } else {
    const Area &opening = overworldMapShown() ? kOverworldOpening : kMapOpening;
    drawPageStone(canvas, page, &opening);
    drawBevel(canvas, opening, true);
    drawTitle(canvas, page);
  }
}

void drawRoomPlate(MenuCanvas &canvas, int32_t name) {
  constexpr float kMargin = 8.0F;
  drawStone(canvas, kPlateStone, kPlate, kPlate);
  drawBevel(canvas, kPlate, false);
  if (name != 0) {
    const float room = kPlate.width - 2.0F * kMargin;
    const float width = canvas.width(name, kPlateTextSize);
    canvas.text(name, kPlate.x + kPlate.width / 2.0F, kPlate.y + kPlate.height / 2.0F,
                Align::Centre, width > room ? kPlateTextSize * room / width : kPlateTextSize,
                Ink::White);
  }
}

int32_t roomName(RoomPage page) {
  if (page == RoomPage::Map) {
    return 0;
  }
  if (page != RoomPage::Items) {
    const RoomCell &cursor = cursorCell(page);
    if (cursor.song != kNoCell) {
      // The words' rows start with the Lullaby, the songs with the warp songs.
      const int32_t row = (cursor.song + kWarpSongs) % kSongCount;
      return songLearned(cursor.song) ? kMenuTextSongName + row : kMenuTextUnknown;
    }
  }
  const uint8_t item = roomItem(page);
  return item == kItemNone ? 0 : kMenuTextItemName + item;
}

void drawRoomPointers(MenuCanvas &canvas) {
  constexpr Tint kGrey = {0.62F, 0.68F, 0.86F};
  constexpr float kIconIn = 6.5F;
  const AtlasPiece &plate = kAtlasRoomPointer;
  canvas.piece(plate, kPointerLeft, kPointerTop, plate.width, plate.height, kGrey);
  AtlasPiece mirrored = plate;
  mirrored.u += mirrored.uWidth;
  mirrored.uWidth = -mirrored.uWidth;
  canvas.piece(mirrored, kPointerRight, kPointerTop, plate.width, plate.height, kGrey);
  const float iconTop = kPointerTop + (plate.height - kPointerIcon) / 2.0F;
  canvas.icon(kIconMenuL, kPointerLeft + kIconIn, iconTop, kPointerIcon);
  canvas.icon(kIconMenuR, kPointerRight + plate.width - kIconIn - kPointerIcon, iconTop,
              kPointerIcon);
}

int roomPointerAt(float x, float y) {
  const AtlasPiece &plate = kAtlasRoomPointer;
  if (y < kPointerTop || y >= kPointerTop + plate.height) {
    return 0;
  }
  if (x >= kPointerLeft && x < kPointerLeft + plate.width) {
    return -1;
  }
  return x >= kPointerRight && x < kPointerRight + plate.width ? 1 : 0;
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
