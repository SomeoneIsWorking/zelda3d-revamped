// The Songs tab: a list of twelve rows at the left, each the song's dot, name and notes as the
// pad's buttons, then the song list a slot opens; right of the rule the cursor's song large, where
// it was learned, its notes on the staff by pitch, what it does, and the slots.
#include "song_menu.hpp"

#include "../common/guest.hpp"
#include "../common/song_sequence.hpp"
#include "menu_pointer.hpp"
#include "menu_text.hpp"
#include "ocarina_songs.hpp"
#include "pause_menu.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "ui_screens.hpp"

namespace z3dmods::mm3d {
namespace {

// The tab's rows by song list entry, without the Goron Lullaby's intro and the scarecrow's song,
// then the song list itself.
inline constexpr uint32_t kRows[] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, songs::kSongList};
inline constexpr int32_t kRowCount = sizeof(kRows) / sizeof(kRows[0]);
inline constexpr uint32_t kMostNotes = kOcarinaSongButtonsSize - 1;

inline constexpr float kListTop = 36.0F;
inline constexpr float kRowPitch = 14.0F;
inline constexpr float kRowLeft = 10.0F;
inline constexpr float kDotLeft = 16.0F;
inline constexpr float kNameLeft = 27.0F;
inline constexpr float kNotesLeft = 134.0F;
inline constexpr float kListTextSize = 9.0F;
inline constexpr float kRuleX = 228.0F;
inline constexpr float kRuleTop = 34.0F;
inline constexpr float kRuleHeight = 180.0F;
inline constexpr float kDetailLeft = 236.0F;
inline constexpr float kTitleMiddle = 44.0F;
inline constexpr float kTitleSize = 13.0F;
inline constexpr float kFromMiddle = 58.0F;
inline constexpr float kFromSize = 8.0F;
inline constexpr float kStaffTop = 66.0F;
inline constexpr float kStaffNotesLeft = 14.0F;
inline constexpr float kStaffNotePitch = 17.0F;
inline constexpr float kStaffNoteSize = 9.0F;
inline constexpr float kDoesTop = 104.0F;
inline constexpr float kDoesSize = 9.0F;
inline constexpr float kSlotsTop = 150.0F;
inline constexpr MenuPrompt kPrompts[] = {
    {&kAtlasPillSlot, 222.0F, kMenuTextAssign, 0},
    {&kAtlasPillA, 296.0F, kMenuTextPlay, kButtonA},
    kMenuClose};

struct SongTexts {
  MenuText names[kRowCount];
  MenuText notes[kRowCount];
  MenuText title;
  MenuText from;
  MenuText does{TextRoom::Paragraph};
  MenuText staff[kMostNotes];
};
constinit SongTexts texts;
constinit int32_t cursor = 0;
// A pressed on a learned song: the tab closes once A is let go, so play does not take the press.
constinit bool playing = false;
// The Gear screen was opened by the song list's slot: the tab shows with the game's own screens too.
constinit bool fromSlot = false;

const uint8_t *save() {
  return reinterpret_cast<const uint8_t *>(kCommonData) + kCommonSave;
}

bool learned(uint32_t entry) {
  return songs::learnedRow(save(), entry) != songs::kNoRow;
}

// A learned song, or the song list once the ocarina is had.
bool available(uint32_t entry) {
  if (entry == songs::kSongList) {
    return guest::read<uint8_t>(save(), kSaveItems + kSlotOcarina) != kItemNone;
  }
  return learned(entry);
}

void drawStaff(MenuCanvas &canvas, uint32_t row) {
  canvas.piece(kAtlasStaff, kDetailLeft, kStaffTop);
  const uint8_t *buttons = songs::buttons(row);
  const uint32_t count = buttons[0] < kMostNotes ? buttons[0] : kMostNotes;
  const float bottom =
      kStaffTop + kMenuStaffTop + kMenuStaffGap * static_cast<float>(kSongNotes - 1);
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t note = buttons[1 + i];
    canvas.text(texts.staff[i], kMenuTextSongNotesPitch + note,
                kDetailLeft + kStaffNotesLeft + kStaffNotePitch * static_cast<float>(i),
                bottom - kMenuStaffGap * static_cast<float>(note), Align::Centre, kStaffNoteSize,
                Ink::Dark);
  }
}

} // namespace

bool songMenuUp() {
  return (singleScreenMenus() || fromSlot) && screens::active() == screens::at(kUiScreenGear);
}

int32_t songMenuEntry() {
  if (!songMenuUp() || !available(kRows[cursor])) {
    return -1;
  }
  return static_cast<int32_t>(kRows[cursor]);
}

void openSongList() {
  fromSlot = true;
  screens::change(kUiScreenGear);
}

void updateSongMenu(uint8_t *play) {
  if (screens::active() != screens::at(kUiScreenGear)) {
    fromSlot = false;
    return;
  }
  if (!songMenuUp()) {
    return;
  }
  // A click on a row puts the cursor on it.
  MenuPoint at{};
  if (menuPress(at) && at.x >= kRowLeft && at.x < kRuleX && at.y >= kListTop &&
      at.y < kListTop + kRowPitch * static_cast<float>(kRowCount)) {
    takeMenuPress();
    cursor = static_cast<int32_t>((at.y - kListTop) / kRowPitch);
  }
  const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed) |
                           guest::read<uint32_t>(play, kPlayInputPressed2);
  if ((pressed & kPadMenuUp) != 0 && cursor > 0) {
    --cursor;
  } else if ((pressed & kPadMenuDown) != 0 && cursor + 1 < kRowCount) {
    ++cursor;
  }
  if ((pressed & kButtonA) != 0 && kRows[cursor] != songs::kSongList && learned(kRows[cursor])) {
    playing = true;
  }
  if (playing && (guest::read<uint32_t>(play, kPlayInputHeld) & kButtonA) == 0) {
    playing = false;
    playSongFromMenu(kRows[cursor]);
    screens::change(kUiScreenMain);
  }
  // The Gear screen sees only what leaves the tab.
  const uint32_t kept = kButtonB | kButtonL | kButtonR;
  guest::write(play, kPlayInputPressed, guest::read<uint32_t>(play, kPlayInputPressed) & kept);
  guest::write(play, kPlayInputPressed2, guest::read<uint32_t>(play, kPlayInputPressed2) & kept);
}

void drawSongMenu(void *manager) {
  MenuCanvas &canvas = beginMenu(manager, MenuTab::Songs, true, kPrompts,
                                 sizeof(kPrompts) / sizeof(kPrompts[0]));
  for (int32_t i = 0; i < kRowCount; ++i) {
    const uint32_t entry = kRows[i];
    const bool list = entry == songs::kSongList;
    const float top = kListTop + kRowPitch * static_cast<float>(i);
    const float middle = top + kAtlasRowOn.height / 2.0F;
    if (i == cursor) {
      canvas.piece(kAtlasRowOn, kRowLeft, top);
    }
    const bool known = available(entry);
    canvas.piece(known ? kAtlasDotOn : kAtlasDotOff, kDotLeft, middle - kAtlasDotOn.height / 2.0F);
    const int32_t name = list ? kMenuTextSongList : known ? kMenuTextSongName + i : kMenuTextUnknown;
    canvas.text(texts.names[i], name, kNameLeft, middle, Align::Left, kListTextSize,
                known ? Ink::Dark : Ink::Faded);
    if (known && !list) {
      canvas.text(texts.notes[i], kMenuTextSongNotes + static_cast<int32_t>(entry), kNotesLeft,
                  middle, Align::Left, kListTextSize, Ink::Dark);
    }
  }
  canvas.piece(kAtlasRule, kRuleX, kRuleTop, 1.0F, kRuleHeight);
  const uint32_t entry = kRows[cursor];
  int32_t song = 0;
  if (entry == songs::kSongList) {
    if (available(entry)) {
      song = static_cast<int32_t>(entry) + 1;
      canvas.text(texts.title, kMenuTextSongList, kDetailLeft, kTitleMiddle, Align::Left, kTitleSize,
                  Ink::Dark);
      canvas.text(texts.does, kMenuTextSongListDoes, kDetailLeft, kStaffTop, Align::Left, kDoesSize,
                  Ink::Dark);
    }
  } else if (learned(entry)) {
    song = static_cast<int32_t>(entry) + 1;
    canvas.text(texts.title, kMenuTextSongName + cursor, kDetailLeft, kTitleMiddle, Align::Left,
                kTitleSize, Ink::Dark);
    canvas.text(texts.from, kMenuTextSongFrom + cursor, kDetailLeft, kFromMiddle, Align::Left,
                kFromSize, Ink::Faded);
    drawStaff(canvas, songs::learnedRow(save(), entry));
    canvas.text(texts.does, kMenuTextSongDoes + cursor, kDetailLeft, kDoesTop, Align::Left,
                kDoesSize, Ink::Dark);
  }
  drawMenuSlots(canvas, kDetailLeft, kSlotsTop, kItemIconNone, static_cast<uint8_t>(song));
}

} // namespace z3dmods::mm3d
