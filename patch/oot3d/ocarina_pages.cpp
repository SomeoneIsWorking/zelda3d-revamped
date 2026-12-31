// The ocarina's two pages on the top screen. The game draws each in its place there
// (ocarina_touch.hpp ocarinaPlace); what of a page has no use there is taken off as the screen is
// built, and our buttons go beside it, from our prompts' sheet (prompts.hpp): Quit on the page
// that plays, Quit and Play on the song list. By touch they stand without
// a button's name. The page's own letters are ocarina_letters.cpp's.
//
// On the song list A, a press on Play and a second press on the song on show play that song: the
// page turns to the one that takes notes, and the song player plays it there (song_player.hpp). B
// puts the ocarina away, and on the page that plays, where the pad's B is a note as it is by its
// place on a 3DS, A does.
#include "ocarina_pages.hpp"

#include "../common/cstick.hpp"
#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "game.hpp"
#include "item_grid.hpp"
#include "menu_layout.hpp"
#include "menu_quads.hpp"
#include "ocarina_letters.hpp"
#include "pause_menu.hpp"
#include "prompts.hpp"
#include "slot_column.hpp"
#include "slot_link.hpp"
#include "slot_places.hpp"
#include "song_player.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's TopHud_Draw, from hooks.s.
void topHudGame(void *state);

namespace {

// A cell of our prompts' sheet by the prompt's name (prompts.hpp), and its size in the sheet's
// pixels.
struct Cell {
  int32_t name[2];
  float size[2];
};
inline constexpr float kCellSide = kSlotSheetCell;
inline constexpr Cell kRing{{kSlotRingCell[0], kSlotRingCell[1]}, {kCellSide, kCellSide}};
inline constexpr Cell kQuitWord{{16, 112}, {32.0F, 16.0F}};
inline constexpr Cell kPlayWord{{48, 112}, {32.0F, 16.0F}};
// What puts the ocarina away while its page takes notes, B being one.
inline constexpr Cell kPlayingQuit{{80, 112}, {kCellSide, kCellSide}};
inline constexpr Cell kCapA{{128, 32}, {kCellSide, kCellSide}};
inline constexpr Cell kCapB{{144, 32}, {kCellSide, kCellSide}};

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
// The page that plays: under the ocarina's left end, where the page's own button was, on the
// canvas; it goes to the view's corner with the page.
inline constexpr Middle kPlayingQuitAt{299.0F, 88.0F};
// The song list: left of the song's name.
inline constexpr Middle kListQuitAt{36.0F, 204.0F};
inline constexpr Middle kListPlayAt{67.0F, 204.0F};
// The middle of the page's button that puts the ocarina away, in the page's pixels.
inline constexpr StylusPoint kPageAway{32, 234};

// The page's tables, and the quads that change on the top screen: X's note and Y's change places,
// as they lie on an Xbox pad, each with its rim, its light and its press; the page's bar and both
// ways of its BACK go, which ours stand for.
inline constexpr QuadTables kPageQuads{kOcarinaScreenQuadPositions, kOcarinaScreenQuadSizes};
// The song list's staff, the batch's first quads: its panel's left end, stretched middle and right
// end, each a cell's corner and size in the page's sheet. They are drawn half a texel in from the
// cells' edges, for the art beside them showed as lines round the panel; the ends stop at the
// texel the middle repeats.
using SetUvsFn = void (*)(void *batch, const float *corner, const float *size, int32_t count,
                          int32_t first);
inline constexpr uint32_t kStaffParts = 3;
inline constexpr float kStaffCells[kStaffParts][4] = {
    {56.5F, 192.5F, 47.0F, 63.0F}, {103.5F, 192.5F, 0.0F, 63.0F}, {103.5F, 192.5F, 32.0F, 63.0F}};
inline constexpr QuadRange kNoteX[] = {{73, 4}, {97, 2}, {105, 1}};
inline constexpr QuadRange kNoteY[] = {{77, 4}, {99, 2}, {106, 1}};
inline constexpr QuadRange kPageUnused[] = {{32, 3}, {48, 2}, {51, 7}, {86, 2}};
inline constexpr float kNoteXToY[] = {-49.0F, 54.0F};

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

StylusPoint stylusPoint() {
  return {guest::read<uint16_t>(kTouchPoint + kTouchPointX),
          guest::read<uint16_t>(kTouchPoint + kTouchPointY)};
}

class Buttons {
public:
  void build(void *sheet) {
    layout_.create(kQuads);
    usePromptSheet(layout_, sheet);
    built_ = true;
  }

  void draw(bool list) {
    if (!built_) {
      return;
    }
    const bool touch = deviceInUse() == HostDevice::Touch;
    if (list) {
      button(kFirst, kListQuitAt, kQuitWord, kCapB, touch);
      button(kSecond, kListPlayAt, kPlayWord, kCapA, touch);
    } else {
      button(kFirst, {kPlayingQuitAt.x + view().toRight(), kPlayingQuitAt.y + view().toTop()},
             kQuitWord, kPlayingQuit, touch);
      put(kSecond, kRing, kOff, kOff, kRingSide, kRingSide);
      put(kSecond + 1, kPlayWord, kOff, kOff, kWordWidth, kWordHeight);
      put(kSecond + 2, kCapA, kOff, kOff, kCapSide, kCapSide);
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
    setPrompt(layout_, quad, cell.name[0], cell.name[1], cell.size[0], cell.size[1]);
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
    const auto held = guest::read<uint32_t>(play, kPlayInputHeld);
    const auto pressed = guest::read<uint32_t>(play, kPlayInputPressed);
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
  // Whether the stylus is on Play, or on the entry that was on show before it came down.
  static bool onSong(int32_t before) {
    const StylusPoint stylus = stylusPoint();
    const PagePoint at = pressedAt(stylus);
    if (within(kListPlayAt, at.x + kWideMargin, at.y)) {
      return true;
    }
    const int32_t entry = entryAt(ocarinaPagePoint(stylus));
    return entry >= 0 && entry == before;
  }

  int32_t shown_ = -1;
  bool up_ = false;
  bool down_ = false;
  bool asked_ = false;
  // Until the screen has taken the turn.
  bool turning_ = false;
};

// The page that plays: the pad's A and B change places in the play input, and ZR turns to the song
// list. On both pages Start and Select put the ocarina away as well.
class PlayPage {
public:
  void update(void *play) {
    const bool zr = readZrHeld();
    const bool press = zr && !zr_;
    zr_ = zr;
    const auto state = guest::read<int32_t>(kOcarinaScreenState);
    turning_ = turning_ && state == kOcarinaScreenPlayTurn;
    if (state == kOcarinaScreenPlay && press && guest::read<int32_t>(kOcarinaScreenCanTurn) == 1) {
      turning_ = true;
      guest::write<int32_t>(kOcarinaScreenState, kOcarinaScreenPlayTurn);
    }
    if (state == kOcarinaScreenClosed) {
      return;
    }
    changePlayInput(play, [state](uint32_t pad) -> uint32_t {
      if ((pad & (kButtonStart | kButtonSelect)) != 0) {
        return kButtonB;
      }
      return state == kOcarinaScreenSongList ? pad & ~kButtonA : asNotes(pad);
    });
  }

  bool turns() const {
    return turning_;
  }

private:
  bool zr_ = false;
  bool turning_ = false;
};

constinit Buttons buttons;
constinit SongList songList;
constinit PlayPage playPage;

} // namespace

void buildOcarinaButtons(void *promptSheet) {
  buttons.build(promptSheet);
  buildOcarinaLetters(promptSheet);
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

bool ocarinaPageTurns() {
  return songList.turns() || playPage.turns();
}

uint32_t asNotes(uint32_t pad) {
  constexpr auto kBoth = static_cast<uint32_t>(kButtonA | kButtonB);
  uint32_t notes = pad & ~kBoth;
  notes |= (pad & kButtonB) != 0 ? kButtonA : 0;
  notes |= (pad & kButtonA) != 0 ? kButtonB : 0;
  return notes;
}

void updateOcarinaPages(void *play) {
  songList.update(play);
  playPage.update(play);
}

// After OcarinaScreen_Init (hooks.s ocarina_init), once a play state.
void initOcarinaQuads() {
  const auto batch = guest::read<uintptr_t>(kOcarinaScreenQuads);
  for (const QuadRange &quads : kNoteX) {
    shiftQuads(batch, kPageQuads, quads, {kNoteXToY[0], kNoteXToY[1]});
  }
  for (const QuadRange &quads : kNoteY) {
    shiftQuads(batch, kPageQuads, quads, {-kNoteXToY[0], -kNoteXToY[1]});
  }
  for (const QuadRange &quads : kPageUnused) {
    shiftQuads(batch, kPageQuads, quads, {kOffScreen, 0.0F});
  }
  for (uint32_t part = 0; part < kStaffParts; ++part) {
    guest::function<SetUvsFn>(kQuadBatchSetUvs)(reinterpret_cast<void *>(batch), kStaffCells[part],
                                                kStaffCells[part] + 2, 1,
                                                static_cast<int32_t>(part));
  }
  hideOcarinaLetters(batch);
}

// TopHud_Draw, overridden: the game's without its A button's ring, and the ocarina's buttons, on
// the song list with the slots' column.
void drawTopHud(void *state) {
  guest::write<uint8_t>(kTopHud + kTopHudDrawNode78, 0);
  if (!roomUp()) {
    topHudGame(state);
  }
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

} // namespace z3dmods::oot3d
