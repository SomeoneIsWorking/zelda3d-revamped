// The Ocarina screen on the top screen (decomp docs/ocarina.md "The screen"): its draw queues the
// game's own pages there, "Play your instrument" or the song list, small in the top left corner
// clear of Link, with Cancel kept at full size in the bottom left corner and the button to the
// other page in the bottom right one, the corners their art is made for. The game hit-tests where
// it draws, so the stylus spreads across the top screen (top_touch_screen.cpp readTouch).
//
// On the song list A, a press on the prompt or a second press on the song on show plays that song:
// the page turns to the one that takes notes, where its slot's player plays it (slot_items.cpp).
#include "ocarina_screen.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "layout_draws.hpp"
#include "menu_text.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"
#include "touch_page.hpp"
#include "pad_commands.hpp"
#include "ui_widget.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);

inline constexpr float kMargin = 4.0F;
inline constexpr float kScale = 0.55F;
inline constexpr PageFrame kFrame{kMargin, kMargin, kScale};

void queueTop(void *manager, void *layout, int32_t order) {
  guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(manager, layout, kDrawQueueTop2, order);
}

// The top screen's right edge is this far right of the touch screen's.
inline constexpr float kRightCorner = 80.0F;

// A page with its corner buttons at full size, each laid in its corner once, as the page is made.
class Page {
public:
  constexpr explicit Page(const char *turnName) : turnName_(turnName) {
  }

  void place(void *layout) {
    kFrame.place(layout);
    if (layout != layout_) {
      layout_ = layout;
      cancel_ = ui::find(layout, "btn_quit_g");
      turn_ = ui::find(layout, turnName_);
    }
    layInCorner(cancel_, 0.0F);
    layInCorner(turn_, kRightCorner);
  }

private:
  // The page's animations move a button's group, never its parts, so the parts carry the place.
  static void layInCorner(uint8_t *group, float right) {
    if (group == nullptr || !ui::scale(group, 1.0F / kScale, 1.0F / kScale)) {
      return; // laid already
    }
    const uint32_t parts = guest::read<uint32_t>(group, kUiWidgetChildCount);
    for (uint32_t i = 0; i < parts; ++i) {
      uint8_t *const part = ui::child(group, i);
      ui::moveX(part, guest::read<float>(part, kUiWidgetTranslate) + right - kMargin);
      ui::moveY(part, guest::read<float>(part, kUiWidgetTranslate + sizeof(float)) - kMargin);
    }
  }

  const char *turnName_;
  void *layout_ = nullptr;
  uint8_t *cancel_ = nullptr;
  uint8_t *turn_ = nullptr;
};

void drawPage(Page &page, void *manager, void *layout, int32_t order) {
  page.place(layout);
  queueTop(manager, layout, order);
}

constinit Page playPage{"btn_music_g"};
constinit Page listPage{"btn_inst_g"};
constinit FrameRoots roots;

// The song list's prompt: right of Cancel, on its middle.
inline constexpr MenuPrompt kPlayPrompt{kMenuTextButtonA, kMenuTextPlay, kButtonA};
inline constexpr float kPromptLeft = 66.0F;
inline constexpr float kPromptMiddle = 226.0F;
inline constexpr float kPromptReach = 12.0F;

// The song list's entries on its page: five to a row, the third row from its second column, and the
// Goron Lullaby's intro in the Lullaby's place.
inline constexpr float kEntriesLeft = 6.0F;
inline constexpr float kEntriesTop = 91.0F;
inline constexpr float kEntryWidth = 62.0F;
inline constexpr float kEntryHeight = 46.0F;
inline constexpr int32_t kEntryColumns = 5;
inline constexpr int32_t kIntroEntry = 7;
inline constexpr int32_t kThirdRowEntry = 11;

struct Press {
  float x;
  float y;
};

bool onEntry(const Press &press, int32_t entry) {
  const int32_t cell = entry < kIntroEntry || entry >= kThirdRowEntry ? entry : entry - 1;
  const auto column = static_cast<float>(cell % kEntryColumns);
  const auto row = static_cast<float>(cell / kEntryColumns);
  const float x = (press.x - kMargin) / kScale - kEntriesLeft - kEntryWidth * column;
  const float y = (press.y - kMargin) / kScale - kEntriesTop - kEntryHeight * row;
  return x >= 0.0F && x < kEntryWidth && y >= 0.0F && y < kEntryHeight;
}

class SongListPlay {
public:
  void readTouch(const void *status) {
    const bool down = guest::read<uint8_t>(status, kTouchStatusTouched) != 0;
    pressed_ = pressed_ || (down && !down_);
    if (down && !down_) {
      press_ = {static_cast<float>(guest::read<uint16_t>(status, kTouchStatusX)),
                static_cast<float>(guest::read<uint16_t>(status, kTouchStatusY))};
    }
    down_ = down;
  }

  bool played(void *play, uint8_t *screen, bool learned) {
    const bool press = pressed_;
    pressed_ = false;
    learned_ = learned;
    if (!ocarinaSongList(screen)) {
      asked_ = false;
      shown_ = -1;
      return false;
    }
    const int32_t before = shown_;
    shown_ = guest::read<int32_t>(screen, kOcarinaScreenSongCursor);
    const bool again = before == shown_ && onEntry(press_, shown_);
    const bool prompt = press_.x >= kPromptLeft && press_.x < promptRight_ &&
                        press_.y >= kPromptMiddle - kPromptReach;
    if (learned && before >= 0 &&
        ((guest::read<uint32_t>(play, kPlayInputPressed) & kButtonA) != 0 ||
         (press && (again || prompt)))) {
      asked_ = true;
    }
    // Once let go: the page it turns to takes A and the stylus for notes.
    if (!asked_ || down_ || (guest::read<uint32_t>(play, kPlayInputHeld) & kButtonA) != 0) {
      return false;
    }
    asked_ = false;
    if (!learned) {
      return false;
    }
    // As the instrument's button turns the page (OcarinaScreen_Update).
    guest::write<uint8_t>(screen, kOcarinaScreenTurning, 1);
    guest::function<void (*)(void *)>(kOcarinaListLayoutClose)(
        guest::read<void *>(screen, kOcarinaScreenListLayout));
    return true;
  }

  void draw(void *manager, int32_t order) {
    if (learned_) {
      promptRight_ = drawLonePrompt(manager, static_cast<uint32_t>(order), kPlayPrompt, kPromptLeft,
                                    kPromptMiddle);
    }
  }

private:
  Press press_{};
  float promptRight_ = 0.0F;
  int32_t shown_ = -1;
  bool down_ = false;
  bool pressed_ = false;
  bool asked_ = false;
  bool learned_ = false;
};

constinit SongListPlay songListPlay;

} // namespace

// OcarinaScreen_Draw's queueing of "Play your instrument" (layout_draws.cpp).
void drawOcarinaPlay(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  drawPage(playPage, manager, layout, order);
}

// OcarinaScreen_Draw's queueing of the song list.
void drawOcarinaList(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  drawPage(listPage, manager, layout, order);
}

// OcarinaScreen_Draw's queueing of the song list's cursor.
void drawOcarinaCursor(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  roots.place(layout, kFrame);
  queueTop(manager, layout, order);
  if (ocarinaSongList(reinterpret_cast<const uint8_t *>(kOcarinaUiScreen))) {
    songListPlay.draw(manager, order);
  }
}

void readOcarinaTouch(const void *status) {
  songListPlay.readTouch(status);
}

bool ocarinaPlays(const uint8_t *screen) {
  return guest::read<uint8_t>(screen, kOcarinaScreenPlayPage) != 0 &&
         guest::read<uint8_t>(screen, kOcarinaScreenTurning) == 0;
}

bool ocarinaSongList(const uint8_t *screen) {
  return guest::read<uint8_t>(screen, kOcarinaScreenPlayPage) == 0 &&
         guest::read<uint8_t>(screen, kOcarinaScreenTurning) == 0;
}

void turnOcarinaPage(uint8_t *screen, bool freePlay) {
  if (!padTurnsOcarina()) {
    return;
  }
  const bool list = ocarinaSongList(screen);
  if (!list && !(freePlay && ocarinaPlays(screen))) {
    return;
  }
  // As the pages' own buttons turn them (OcarinaScreen_Update).
  guest::write<uint8_t>(screen, kOcarinaScreenTurning, 1);
  guest::function<void (*)(void *)>(list ? kOcarinaListLayoutClose : kOcarinaPlayLayoutClose)(
      guest::read<void *>(screen, list ? kOcarinaScreenListLayout : kOcarinaScreenPlayLayout));
}

bool songListPlayed(void *play, uint8_t *screen, bool learned) {
  return songListPlay.played(play, screen, learned);
}

} // namespace z3dmods::mm3d
