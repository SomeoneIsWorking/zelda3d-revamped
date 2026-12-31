#include "room_menu.hpp"

#include "../common/guest.hpp"
#include "../common/song_sequence.hpp"
#include "gear_menu.hpp"
#include "item_menu.hpp"
#include "menu_text.hpp"
#include "slot_link.hpp"
#include "song_menu.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"

namespace z3dmods::mm3d {
namespace {

using Parts = RoomParts<MenuCanvas, AtlasPiece>;
inline constexpr Parts kParts{
    Parts::Art{&kAtlasRoomStone,
               {{&kAtlasRoomBevelTl, &kAtlasRoomBevelT, &kAtlasRoomBevelTr},
                {&kAtlasRoomBevelL, nullptr, &kAtlasRoomBevelR},
                {&kAtlasRoomBevelBl, &kAtlasRoomBevelB, &kAtlasRoomBevelBr}},
               &kAtlasRoomShade,
               nullptr,
               &kAtlasRoomPicked,
               &kAtlasRoomPointer,
               &kAtlasRoomDigits,
               &kAtlasRoomHeart,
               &kAtlasRoomHeartFull}};

// All four pages are one stone.
inline constexpr RoomStone kPageStone = {{0.40F, 0.41F, 0.26F}, {0.66F, 0.66F, 0.45F}};
inline constexpr RoomStone kPlateStone = {{0.42F, 0.41F, 0.27F}, {0.52F, 0.51F, 0.34F}};
inline constexpr Tint kPointerTint = {0.70F, 0.68F, 0.44F};
inline constexpr int32_t kPageTitle[kRoomPages] = {kMenuTextTabItems, kMenuTextTabMap,
                                                   kMenuTextQuestStatus, kMenuTextTabMasks};
inline constexpr float kPlateTextSize = 14.0F;

// The openings the scene shows through, dark, and the map's, as wide as the top screen's picture
// makes it.
inline constexpr RoomArea kGridOpening = {24.0F, 19.0F, 192.0F, 131.0F};
inline constexpr float kMapScale = 0.54F;
inline constexpr RoomArea kMapOpening = {12.0F, 20.0F, kTopWidth * kMapScale,
                                         kTopHeight * kMapScale};

// The items' and the masks' cells, four rows in the middle of their opening.
inline constexpr float kItemSide = 28.0F;
inline constexpr float kItemPitch = 32.0F;
inline constexpr float kItemsTop = 22.0F;
inline constexpr float kTakenLift = 5.0F;

// What Quest Status holds: a cell of the Gear screen's, or a row of the songs'.
struct RoomCell {
  uint8_t gear;
  int8_t song;
  float x;
  float y;
  float side;
};
inline constexpr uint8_t kNoGear = 0xFF;
inline constexpr int8_t kNoSong = -1;
inline constexpr float kSongSide = 17.0F;
inline constexpr float kSongPitch = 19.0F;
inline constexpr float kSongsLeft = 14.0F;
constexpr RoomCell gear(int cell, float x, float y, float side) {
  return {static_cast<uint8_t>(cell), kNoSong, x, y, side};
}
constexpr RoomCell song(int row, int column, float y) {
  return {kNoGear, static_cast<int8_t>(row), kSongsLeft + kSongPitch * static_cast<float>(column),
          y, kSongSide};
}
// The songs of the four temples and the Oath under the others, as the N64 game has them; the Song
// of Time's two other ways at the ends of the rows.
inline constexpr float kSongsFirst = 84.0F;
inline constexpr float kSongsSecond = 102.0F;
inline constexpr float kKeptY = 64.0F;
inline constexpr float kKeptSide = 17.0F;
inline constexpr float kRemainsSide = 27.0F;
inline constexpr float kWornSide = 26.0F;
inline constexpr RoomCell kQuestCells[] = {
    gear(kGearCellNotebook, 10.0F, 21.0F, 24.0F),
    gear(kGearCellHeartPieces, 39.0F, 18.0F, 34.0F),
    // The ocarina is the song list's row, which a slot takes.
    {kNoGear, kSongMenuRows - 1, 80.0F, 20.0F, 20.0F},
    gear(kGearCellDekuPipes, 103.0F, 20.0F, 20.0F),
    gear(kGearCellGoronDrums, 80.0F, 42.0F, 20.0F),
    gear(kGearCellZoraGuitar, 103.0F, 42.0F, 20.0F),
    gear(kGearCellEventItem, 11.0F, kKeptY, kKeptSide),
    gear(kGearCellEventItem + 1, 31.0F, kKeptY, kKeptSide),
    gear(kGearCellEventItem + 2, 51.0F, kKeptY, kKeptSide),
    gear(kGearCellEventItem + 3, 71.0F, kKeptY, kKeptSide),
    gear(kGearCellPictograph, 91.0F, kKeptY, kKeptSide),
    gear(kGearCellFishingPass, 111.0F, kKeptY, kKeptSide),
    song(0, 0, kSongsFirst),
    song(1, 1, kSongsFirst),
    song(2, 2, kSongsFirst),
    song(3, 3, kSongsFirst),
    song(4, 4, kSongsFirst),
    song(10, 5, kSongsFirst),
    song(5, 0, kSongsSecond),
    song(6, 1, kSongsSecond),
    song(7, 2, kSongsSecond),
    song(8, 3, kSongsSecond),
    song(9, 4, kSongsSecond),
    song(11, 5, kSongsSecond),
    gear(kGearCellRemains, 168.0F, 17.0F, kRemainsSide),
    gear(kGearCellRemains + 1, 196.0F, 35.0F, kRemainsSide),
    gear(kGearCellRemains + 2, 168.0F, 53.0F, kRemainsSide),
    gear(kGearCellRemains + 3, 140.0F, 35.0F, kRemainsSide),
    gear(kGearCellSword, 139.0F, 88.0F, kWornSide),
    gear(kGearCellShield, 199.0F, 88.0F, kWornSide),
    gear(kGearCellWallet, 169.0F, 105.0F, kWornSide),
    gear(kGearCellQuiver, 139.0F, 122.0F, kWornSide),
    gear(kGearCellBombBag, 199.0F, 122.0F, kWornSide),
};
inline constexpr int32_t kQuestCellCount = sizeof(kQuestCells) / sizeof(kQuestCells[0]);
inline constexpr RoomArea kKeptTray = {8.0F, 61.0F, 123.0F, 22.0F};
inline constexpr RoomArea kWornTray = {134.0F, 84.0F, 96.0F, 68.0F};
// The songs' notes by row: the temples' in their colours, the others white.
inline constexpr int32_t kTempleSongFirst = 5;
inline constexpr Tint kTempleSongs[] = {{0.35F, 0.85F, 0.35F},
                                        {0.95F, 0.35F, 0.25F},
                                        {0.35F, 0.55F, 1.0F},
                                        {1.0F, 0.65F, 0.2F},
                                        {0.95F, 0.6F, 1.0F}};
inline constexpr int32_t kTempleSongCount = sizeof(kTempleSongs) / sizeof(kTempleSongs[0]);
inline constexpr Tint kSongUnknown = {0.20F, 0.21F, 0.13F};
inline constexpr size_t kStaffNotes = 8;

struct RoomTexts {
  MenuText titles[kRoomPages];
  MenuText edges[kRoomPages];
  MenuText plate;
  MenuText left;
  MenuText right;
  MenuText staff[kStaffNotes];
};
constinit RoomTexts texts;
constinit int32_t questCursor = 0;

// The way from the cursor's middle to its first ring, of length 1.
struct Way {
  float x;
  float y;
};
constinit Way ringWay = {0.7071F, 0.7071F};

MenuTab tabOf(RoomPage page) {
  return page == RoomPage::Masks ? MenuTab::Masks : MenuTab::Items;
}

uintptr_t gridScreen(RoomPage page) {
  return page == RoomPage::Masks ? kMasksUiScreen : kItemsUiScreen;
}

uint32_t cursorColumn(RoomPage page) {
  return static_cast<uint32_t>(guest::read<int8_t>(gridScreen(page) + kItemScreenCursorColumn));
}

uint32_t cursorRow(RoomPage page) {
  return static_cast<uint32_t>(guest::read<int8_t>(gridScreen(page) + kItemScreenCursorRow));
}

float gridLeft(RoomPage page) {
  constexpr float kGap = kItemPitch - kItemSide;
  return (kRoomPageWidth - kItemPitch * static_cast<float>(itemTabColumns(tabOf(page))) + kGap) /
         2.0F;
}

// The page's name, carved into its head.
void drawTitle(MenuCanvas &canvas, RoomPage page) {
  const auto index = static_cast<size_t>(page);
  canvas.text(texts.edges[index], kPageTitle[index], kRoomPageWidth / 2.0F + kRoomTitleEdge,
              kRoomTitleMiddle + kRoomTitleEdge, Align::Centre, kRoomTitleSize, Ink::Paper);
  canvas.text(texts.titles[index], kPageTitle[index], kRoomPageWidth / 2.0F, kRoomTitleMiddle,
              Align::Centre, kRoomTitleSize, Ink::Carved);
}

// The cursor: four rings going round a cell.
void drawCursor(MenuCanvas &canvas, float x, float y, float side) {
  // The rings pass the cell's corners closely.
  constexpr float kReach = 0.68F;
  const float ring = kAtlasRoomRing.width;
  const float reach = side * kReach;
  Way way = ringWay;
  for (int i = 0; i < 4; ++i) {
    canvas.piece(kAtlasRoomRing, x + side / 2.0F + way.x * reach - ring / 2.0F,
                 y + side / 2.0F + way.y * reach - ring / 2.0F);
    way = {-way.y, way.x};
  }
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

template <typename Visit> void eachItem(RoomPage page, const Visit &visit) {
  const MenuTab tab = tabOf(page);
  for (uint32_t row = 0; row < kMenuGridRows; ++row) {
    for (uint32_t column = 0; column < itemTabColumns(tab); ++column) {
      const GridCell cell = itemTabCell(tab, column, row);
      if (cell.item != kItemIconNone) {
        visit(cell, gridLeft(page) + kItemPitch * static_cast<float>(column),
              kItemsTop + kItemPitch * static_cast<float>(row),
              column == cursorColumn(page) && row == cursorRow(page));
      }
    }
  }
}

void drawGridPage(MenuCanvas &canvas, RoomPage page, bool lit) {
  kParts.page(canvas, kPageStone, &kGridOpening);
  kParts.opening(canvas, kGridOpening);
  eachItem(page, [&](const GridCell &cell, float x, float y, bool) {
    if (heldBySlot(cell.item)) {
      kParts.picked(canvas, x, y, kItemSide);
    }
  });
  eachItem(page, [&](const GridCell &cell, float x, float y, bool chosen) {
    const float lift = lit && chosen && itemTaken() ? kTakenLift : 0.0F;
    canvas.item(cell.item, x + kItemSide / 2.0F - lift, y + kItemSide / 2.0F - lift,
                kItemSide + lift, cell.count);
  });
  if (lit && cursorColumn(page) < itemTabColumns(tabOf(page))) {
    drawCursor(canvas, gridLeft(page) + kItemPitch * static_cast<float>(cursorColumn(page)),
               kItemsTop + kItemPitch * static_cast<float>(cursorRow(page)), kItemSide);
  }
  drawTitle(canvas, page);
}

void drawSong(MenuCanvas &canvas, const RoomCell &at) {
  if (at.song == kSongMenuRows - 1) {
    if (songRowKnown(at.song)) {
      canvas.item(inventoryItem(kSlotOcarina), at.x + at.side / 2.0F, at.y + at.side / 2.0F,
                  at.side, false);
    }
    return;
  }
  const AtlasPiece &note = kAtlasRoomNote;
  const int32_t temple = at.song - kTempleSongFirst;
  const Tint tint = !songRowKnown(at.song)                     ? kSongUnknown
                    : temple >= 0 && temple < kTempleSongCount ? kTempleSongs[temple]
                                                               : Tint{};
  canvas.piece(note, at.x + (at.side - note.width) / 2.0F, at.y + (at.side - note.height) / 2.0F,
               note.width, note.height, tint, tint);
}

// The song's notes on the staff, a line a pitch from the lowest at its foot.
void drawStaffSong(MenuCanvas &canvas, int32_t row) {
  constexpr float kFirst = 12.0F;
  constexpr float kPitch = 13.0F;
  constexpr float kSize = 11.0F;
  constexpr float kFoot = kRoomStaffTop + kRoomStaffGap * static_cast<float>(kSongNotes - 1);
  const uint8_t *notes = songRowNotes(row);
  if (notes == nullptr) {
    return;
  }
  for (uint32_t i = 0; i < notes[0] && i < kStaffNotes; ++i) {
    const uint8_t note = notes[1 + i];
    canvas.text(texts.staff[i], kMenuTextSongNotesPitch + note,
                kRoomStaffLeft + kFirst + kPitch * static_cast<float>(i),
                kFoot - kRoomStaffGap * static_cast<float>(note), Align::Centre, kSize, Ink::White);
  }
}

void drawQuestPage(MenuCanvas &canvas, bool lit) {
  // The left half first, one quarter after another.
  constexpr float kHeartOrder[4][2] = {{0.0F, 0.0F}, {0.0F, 0.5F}, {0.5F, 0.5F}, {0.5F, 0.0F}};
  kParts.page(canvas, kPageStone, nullptr);
  kParts.bevel(canvas, kKeptTray, true);
  kParts.bevel(canvas, kWornTray, true);
  kParts.staff(canvas, kSongNotes);
  for (const RoomCell &at : kQuestCells) {
    if (at.song != kNoSong) {
      drawSong(canvas, at);
    } else if (at.gear == kGearCellHeartPieces) {
      kParts.heart(canvas, at.x, at.y, at.side, heartPieces(), kHeartOrder);
    } else if (gearCellHeld(at.gear)) {
      canvas.icon(gearCellFrame(at.gear), at.x + at.side / 2.0F, at.y + at.side / 2.0F, at.side);
    }
  }
  const RoomCell &cursor = kQuestCells[questCursor];
  if (lit) {
    drawCursor(canvas, cursor.x, cursor.y, cursor.side);
    if (cursor.song != kNoSong) {
      drawStaffSong(canvas, cursor.song);
    }
  }
  drawTitle(canvas, RoomPage::Quest);
}

int32_t roomName(RoomPage page) {
  if (page == RoomPage::Map) {
    return 0;
  }
  if (page == RoomPage::Quest) {
    const RoomCell &cursor = kQuestCells[questCursor];
    if (cursor.song != kNoSong) {
      return songRowName(cursor.song);
    }
    return gearCellHeld(cursor.gear) || cursor.gear == kGearCellHeartPieces
               ? kMenuTextItemName + gearCellText(cursor.gear)
               : 0;
  }
  const uint8_t item = roomItem(page);
  return item == kItemIconNone ? 0 : kMenuTextItemName + item;
}

// The Songs tab stands behind Quest Status: up while the cursor is on a song, which it then takes,
// plays and gives to a slot.
void placeQuestCursor(int32_t to) {
  questCursor = to;
  const RoomCell &cursor = kQuestCells[to];
  if ((cursor.song != kNoSong) != songMenuUp()) {
    showSongs(cursor.song != kNoSong);
  }
  if (cursor.song != kNoSong) {
    placeSongCursor(cursor.song);
  }
}

} // namespace

void stepRoomCursor() {
  // Six degrees a tick, once round in two seconds.
  constexpr float kSine = 0.104528F;
  constexpr float kCosine = 0.994522F;
  const Way way = {ringWay.x * kCosine - ringWay.y * kSine,
                   ringWay.x * kSine + ringWay.y * kCosine};
  // Kept at length 1.
  const float keep = (3.0F - way.x * way.x - way.y * way.y) / 2.0F;
  ringWay = {way.x * keep, way.y * keep};
}

ScreenScale roomMapPlacing() {
  // As a scale about a point, on the page laid flat at the canvas's top left.
  return {kMapScale, kMapScale, kMapOpening.x / (1.0F - kMapScale),
          kMapOpening.y / (1.0F - kMapScale)};
}

RoomArea roomMapOpening() {
  return kMapOpening;
}

void drawRoomPage(MenuCanvas &canvas, RoomPage page, bool lit) {
  if (page == RoomPage::Quest) {
    drawQuestPage(canvas, lit);
  } else if (page != RoomPage::Map) {
    drawGridPage(canvas, page, lit);
  } else {
    kParts.page(canvas, kPageStone, &kMapOpening);
    if (lit) {
      // The game's map there, or its own dark.
      kParts.bevel(canvas, kMapOpening, true);
    } else {
      kParts.opening(canvas, kMapOpening);
    }
    drawTitle(canvas, page);
  }
}

void drawRoomPlate(MenuCanvas &canvas, const RoomPage *page) {
  kParts.plate(canvas, kPlateStone);
  if (const int32_t name = page == nullptr ? 0 : roomName(*page); name != 0) {
    canvas.text(texts.plate, name, kRoomPlate.x + kRoomPlate.width / 2.0F,
                kRoomPlate.y + kRoomPlate.height / 2.0F, Align::Centre, kPlateTextSize, Ink::White,
                kRoomPlate.width - 2.0F * kRoomPlateMargin);
  }
}

void drawRoomPointers(MenuCanvas &canvas) {
  // A button's icon sits this share of its size below its line's middle.
  constexpr float kIconDrop = 0.13F;
  kParts.pointers(canvas, kPointerTint);
  const AtlasPiece &plate = kAtlasRoomPointer;
  const float middle = kRoomPointerTop + plate.height / 2.0F - kRoomPointerIcon * kIconDrop;
  const float in = kRoomPointerIconIn + kRoomPointerIcon / 2.0F;
  canvas.text(texts.left, kMenuTextButtonL, kRoomPointerLeft + in, middle, Align::Centre,
              kRoomPointerIcon, Ink::Dark);
  canvas.text(texts.right, kMenuTextButtonR, kParts.pointerRight() + plate.width - in, middle,
              Align::Centre, kRoomPointerIcon, Ink::Dark);
}

int roomPointerAt(float x, float y) {
  return kParts.pointerAt(x, y);
}

void drawRoomStone(MenuCanvas &canvas, const RoomArea &area) {
  kParts.stone(canvas, kPlateStone, area, area);
  kParts.bevel(canvas, area, false);
}

uint32_t clickRoomPage(RoomPage page, float x, float y) {
  if (page == RoomPage::Map) {
    return 0;
  }
  if (page == RoomPage::Quest) {
    for (int32_t i = 0; i < kQuestCellCount; ++i) {
      const RoomCell &at = kQuestCells[i];
      if (x < at.x || x >= at.x + at.side || y < at.y || y >= at.y + at.side) {
        continue;
      }
      if (i == questCursor) {
        return kButtonA;
      }
      placeQuestCursor(i);
      return 0;
    }
    return 0;
  }
  const float across = x - gridLeft(page);
  const float down = y - kItemsTop;
  if (across < 0.0F || down < 0.0F) {
    return 0;
  }
  const auto column = static_cast<uint32_t>(across / kItemPitch);
  const auto row = static_cast<uint32_t>(down / kItemPitch);
  if (column >= itemTabColumns(tabOf(page)) || row >= kMenuGridRows) {
    return 0;
  }
  if (column == cursorColumn(page) && row == cursorRow(page)) {
    return kButtonA;
  }
  dropItem();
  auto *screen = reinterpret_cast<uint8_t *>(gridScreen(page));
  guest::write(screen, kItemScreenCursorColumn, static_cast<int8_t>(column));
  guest::write(screen, kItemScreenCursorRow, static_cast<int8_t>(row));
  return 0;
}

bool updateQuestPage(uint8_t *play) {
  constexpr uint32_t kDirections = kPadMenuUp | kPadMenuDown | kPadMenuLeft | kPadMenuRight;
  const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed);
  const uint32_t repeated = guest::read<uint32_t>(play, kPlayInputPressed2);
  const uint32_t moved = pressed | repeated;
  const int across = (moved & kPadMenuRight) != 0 ? 1 : (moved & kPadMenuLeft) != 0 ? -1 : 0;
  const int down = (moved & kPadMenuDown) != 0 ? 1 : (moved & kPadMenuUp) != 0 ? -1 : 0;
  int32_t to = questCursor;
  if (across != 0 || down != 0) {
    to = nearestRoomCell(kQuestCells, kQuestCellCount, to, across, across != 0 ? 0 : down);
  }
  placeQuestCursor(to);
  const RoomCell &cursor = kQuestCells[to];
  uint32_t kept = ~kDirections;
  if (cursor.gear != kNoGear) {
    kept = kButtonB | kButtonL | kButtonR;
    guest::write(reinterpret_cast<uint8_t *>(kGearUiScreen), kGearScreenCursorCell, cursor.gear);
    // The game shows the Pictograph Box's picture on A.
    if (cursor.gear == kGearCellPictograph) {
      kept |= kButtonA;
    }
  }
  guest::write(play, kPlayInputPressed, pressed & kept);
  guest::write(play, kPlayInputPressed2, repeated & kept);
  return cursor.gear == kGearCellNotebook && notebookOwned() && (pressed & kButtonA) != 0;
}

size_t questPagePrompts(MenuPrompt *prompts) {
  const RoomCell &cursor = kQuestCells[questCursor];
  size_t count = 0;
  if (cursor.song != kNoSong) {
    if (songTaken()) {
      prompts[count++] = {kMenuTextButtonA, kMenuTextCancel, kButtonA};
    } else if (songRowKnown(cursor.song)) {
      prompts[count++] = {kMenuTextButtonA, kMenuTextTake, kButtonA};
      if (songMenuPlays()) {
        prompts[count++] = {kMenuTextButtonX, kMenuTextPlay, kButtonX};
      }
    }
  } else if ((cursor.gear == kGearCellPictograph && pictureHeld()) ||
             (cursor.gear == kGearCellNotebook && notebookOwned())) {
    prompts[count++] = {kMenuTextButtonA, kMenuTextView, kButtonA};
  }
  return count;
}

uint8_t roomItem(RoomPage page) {
  if (page != RoomPage::Items && page != RoomPage::Masks) {
    return kItemIconNone;
  }
  const MenuTab tab = tabOf(page);
  const uint32_t column = cursorColumn(page);
  return column < itemTabColumns(tab) ? itemTabCell(tab, column, cursorRow(page)).item
                                      : static_cast<uint8_t>(kItemIconNone);
}

} // namespace z3dmods::mm3d
