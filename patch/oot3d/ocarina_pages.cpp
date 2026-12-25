// The ocarina's two pages on the top screen. The One Screen copies the game's page there; over it
// go our buttons, cells of the slots' sheet (sets/hud, slot_places.hpp), so the texture pack draws
// them from vector art and its keyboard image shows the keys: Quit and the song list's button on
// the page that plays, Quit and Play on the song list. By touch they stand without a button's name.
//
// On the song list A, a press on Play and a second press on the song on show play that song: the
// page turns to the one that takes notes, and the song player plays it there (song_player.hpp). B
// puts the ocarina away. The One Screen gives the game the ocarina's A as B and its B as A
// (its source/input/policy.h), and the game puts the ocarina away on B, so the list's buttons are
// put right after it has.
#include "ocarina_pages.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "item_grid.hpp"
#include "menu_layout.hpp"
#include "slot_column.hpp"
#include "slot_link.hpp"
#include "slot_places.hpp"
#include "song_player.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The One Screen's Ocarina_Draw and Tos_Before, from hooks.s.
void topOcarinaGame();
void bridgeInputGame(void *play);

namespace {

// A cell of the slots' sheet, in its pixels.
struct Cell {
  float corner[2];
  float size[2];
};
inline constexpr float kCellSide = kSlotSheetCell;
inline constexpr Cell kRing{{kSlotRingCell[0], kSlotRingCell[1]}, {kCellSide, kCellSide}};
inline constexpr Cell kQuitWord{{16.0F, 112.0F}, {32.0F, 16.0F}};
inline constexpr Cell kPlayWord{{48.0F, 112.0F}, {32.0F, 16.0F}};
// What puts the ocarina away while its page takes notes, B being one.
inline constexpr Cell kPlayingQuit{{80.0F, 112.0F}, {kCellSide, kCellSide}};
inline constexpr Cell kCapA{{128.0F, 32.0F}, {kCellSide, kCellSide}};
inline constexpr Cell kCapB{{144.0F, 32.0F}, {kCellSide, kCellSide}};
inline constexpr Cell kCapSongs{{160.0F, 16.0F}, {kCellSide, kCellSide}};

// In the top screen's pixels: a button's ring, its word across it and its cap's side. A cap hangs
// off its button's top left corner as a slot's label does.
inline constexpr float kRingSide = 26.0F;
inline constexpr float kWordWidth = 18.0F;
inline constexpr float kWordHeight = 9.0F;
inline constexpr float kCapSide = 12.0F;
inline constexpr float kCapHang = 3.0F;

struct Middle {
  float x;
  float y;
};
// The page that plays: under the ocarina's left end, where the page's own button is (its middle on
// The One Screen's copy); and the top left corner of the song list's button.
inline constexpr Middle kPlayingQuitAt{299.0F, 88.0F};
inline constexpr float kSongsButtonCorner[2] = {370.0F, 78.0F};
// The song list: left of the song's name.
inline constexpr Middle kListQuitAt{36.0F, 204.0F};
inline constexpr Middle kListPlayAt{67.0F, 204.0F};
// The middle of the page's button that puts the ocarina away, in the page's pixels.
inline constexpr StylusPoint kPageAway{32, 234};

// The song list's entries on its page, four to a row (OcarinaScreen_Update's own reading).
inline constexpr uint32_t kEntriesLeft = 16;
inline constexpr uint32_t kEntriesTop = 62;
inline constexpr uint32_t kEntryWidth = 72;
inline constexpr uint32_t kEntryHeight = 44;
inline constexpr uint32_t kEntryColumns = 4;

bool within(const Middle &middle, float x, float y) {
  constexpr float kReach = kRingSide / 2.0F;
  return x >= middle.x - kReach && x < middle.x + kReach && y >= middle.y - kReach &&
         y < middle.y + kReach;
}

int32_t entryAt(const StylusPoint &page) {
  if (page.x < kEntriesLeft || page.y < kEntriesTop) {
    return -1;
  }
  const uint32_t column = (page.x - kEntriesLeft) / kEntryWidth;
  const uint32_t row = (page.y - kEntriesTop) / kEntryHeight;
  return column < kEntryColumns && row * kEntryColumns < kSongCount
             ? static_cast<int32_t>(row * kEntryColumns + column)
             : -1;
}

StylusPoint stylus() {
  return {guest::read<uint16_t>(kTouchPoint + kTouchPointX),
          guest::read<uint16_t>(kTouchPoint + kTouchPointY)};
}

class Buttons {
public:
  void build(void *sheet) {
    layout_.create(kQuads);
    layout_.sheet(sheet, kSlotSheetSize[0], kSlotSheetSize[1]);
    built_ = true;
  }

  void draw(bool list) {
    if (!built_) {
      return;
    }
    const bool touch = static_cast<HostDevice>(slotLink().device) == HostDevice::Touch;
    if (list) {
      button(kFirst, kListQuitAt, kQuitWord, kCapB, touch);
      button(kSecond, kListPlayAt, kPlayWord, kCapA, touch);
    } else {
      button(kFirst, kPlayingQuitAt, kQuitWord, kPlayingQuit, touch);
      put(kSecond, kRing, kOff, kOff, kRingSide, kRingSide);
      put(kSecond + 1, kPlayWord, kOff, kOff, kWordWidth, kWordHeight);
      cap(kSecond + 2, kCapSongs, kSongsButtonCorner[0], kSongsButtonCorner[1], touch);
    }
    layout_.fade(1.0F);
    layout_.draw();
  }

private:
  // A button's quads: its ring, its word and its cap.
  static constexpr uint32_t kFirst = 0;
  static constexpr uint32_t kSecond = 3;
  static constexpr uint32_t kQuads = 6;
  // Past the screen's right edge.
  static constexpr float kOff = 1000.0F;

  void put(uint32_t quad, const Cell &cell, float x, float y, float width, float height) const {
    layout_.cell(quad, cell.corner, cell.size);
    layout_.place(quad, x, y, width, height);
  }

  void cap(uint32_t quad, const Cell &cell, float x, float y, bool touch) const {
    put(quad, cell, touch ? kOff : x - kCapHang, y - kCapHang, kCapSide, kCapSide);
  }

  void button(uint32_t quad, const Middle &middle, const Cell &word, const Cell &button,
              bool touch) const {
    const float left = middle.x - kRingSide / 2.0F;
    const float top = middle.y - kRingSide / 2.0F;
    put(quad, kRing, left, top, kRingSide, kRingSide);
    put(quad + 1, word, middle.x - kWordWidth / 2.0F, middle.y - kWordHeight / 2.0F, kWordWidth,
        kWordHeight);
    cap(quad + 2, button, left, top, touch);
  }

  MenuLayout layout_;
  bool built_ = false;
};

// The song list's buttons and the presses that play the song on show.
class SongList {
public:
  void update(void *play) {
    const bool down = guest::read<uint8_t>(kTouchPoint + kTouchPointHeld) != 0;
    const bool press = down && !down_;
    down_ = down;
    const auto state = guest::read<int32_t>(kOcarinaScreenState);
    turning_ = turning_ && state == kOcarinaScreenSongListTurn;
    if (state != kOcarinaScreenSongList) {
      up_ = false;
      asked_ = false;
      return;
    }
    // The press that opened the list is not one on it.
    const bool settled = up_;
    const int32_t before = shown_;
    up_ = true;
    shown_ = guest::read<int32_t>(kOcarinaSongListShown);
    const uint32_t held = asPressed(play, kPlayInputHeld);
    const uint32_t pressed = asPressed(play, kPlayInputPressed);
    if (settled && songOnShow() >= 0 && ((pressed & kButtonA) != 0 || (press && onSong(before)))) {
      asked_ = true;
    }
    // Once let go: the page it turns to takes A and the stylus for notes.
    if (asked_ && (held & kButtonA) == 0 && !down &&
        guest::read<int32_t>(kOcarinaScreenCanTurn) == 1) {
      asked_ = false;
      if (const int32_t song = songOnShow(); song >= 0) {
        playSong(static_cast<uint8_t>(song));
        playMenuSound(kSfxMenuDecide);
        turning_ = true;
        guest::write<int32_t>(kOcarinaScreenState, kOcarinaScreenSongListTurn);
      }
    }
  }

  bool turns() const {
    return turning_;
  }

private:
  // A field of the play input as the player pressed it, with the ocarina's A and B put right: the
  // game's keeps B, which puts the ocarina away, and loses A.
  static uint32_t asPressed(void *play, uint32_t field) {
    const uint32_t given = guest::read<uint32_t>(play, field);
    uint32_t real = given & ~static_cast<uint32_t>(kButtonA | kButtonB);
    real |= (given & kButtonB) != 0 ? kButtonA : 0;
    real |= (given & kButtonA) != 0 ? kButtonB : 0;
    guest::write<uint32_t>(play, field, real & ~static_cast<uint32_t>(kButtonA));
    return real;
  }

  // Whether the stylus is on Play, or on the entry that was on show before it came down.
  static bool onSong(int32_t before) {
    const StylusPoint at = stylus();
    if (within(kListPlayAt, static_cast<float>(at.x) + kWideMargin, static_cast<float>(at.y))) {
      return true;
    }
    const int32_t entry = entryAt(ocarinaPagePoint(at));
    return entry >= 0 && entry == before;
  }

  int32_t shown_ = -1;
  bool up_ = false;
  bool down_ = false;
  bool asked_ = false;
  // Until the screen has taken the turn.
  bool turning_ = false;
};

constinit Buttons buttons;
constinit SongList songList;

} // namespace

void buildOcarinaButtons(void *slotSheet) {
  buttons.build(slotSheet);
}

bool songListButton(float topX, float topY, StylusPoint &page) {
  if (within(kListQuitAt, topX, topY)) {
    page = kPageAway;
    return true;
  }
  if (within(kListPlayAt, topX, topY)) {
    page = {0, 0};
    return true;
  }
  return false;
}

int32_t songOnShow() {
  const int32_t entry = guest::read<int32_t>(kOcarinaSongListShown);
  if (entry < 0 || entry >= kSongCount) {
    return -1;
  }
  const auto item = guest::read<uint32_t>(kOcarinaSongListItems +
                                          static_cast<uint32_t>(entry) * sizeof(uint32_t));
  if (item < kItemSongMinuet || item > kItemSongStorms) {
    return -1;
  }
  const uint32_t song = item - kItemSongMinuet;
  const auto learned = guest::read<uint32_t>(kSaveContext + kSaveInventory + kInventoryQuestItems);
  return ((learned >> (kQuestSongMinuet + song)) & 1U) != 0 ? static_cast<int32_t>(song) : -1;
}

bool songListTurns() {
  return songList.turns();
}

// The One Screen's Ocarina_Draw, overridden: its copy of the ocarina's screen on the top screen, in
// that screen's pixels, and over it our buttons and on the song list the slots' column.
void drawTopOcarina() {
  topOcarinaGame();
  switch (guest::read<int32_t>(kOcarinaScreenState)) {
  case kOcarinaScreenSongList:
    drawSongListSlots();
    buttons.draw(true);
    break;
  case kOcarinaScreenPlay:
    buttons.draw(false);
    break;
  default:
    break;
  }
}

// The One Screen's Tos_Before, overridden: the pad's buttons given to the game, then the list's.
void bridgeInput(void *play) {
  bridgeInputGame(play);
  if (play != nullptr) {
    songList.update(play);
  }
}

} // namespace z3dmods::oot3d
