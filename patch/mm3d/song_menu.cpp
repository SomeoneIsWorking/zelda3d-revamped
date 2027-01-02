// The Songs tab: a list of twelve rows at the left, each the song's dot, name and notes as the
// pad's buttons, then the song list a slot opens and the ocarina alone; right of the rule the
// cursor's song large, where it was learned, its notes on the staff by pitch, what it does, and the
// slots.
#include "song_menu.hpp"

#include "../common/coloured_notes.hpp"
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
// then the song list itself and the ocarina.
inline constexpr uint32_t kRows[] = {
    0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, songs::kSongList, songs::kOcarina};
inline constexpr int32_t kRowCount = sizeof(kRows) / sizeof(kRows[0]);
static_assert(kRowCount == kSongMenuRows && kRows[kSongListRow] == songs::kSongList &&
              kRows[kOcarinaRow] == songs::kOcarina);
inline constexpr uint32_t kMostNotes = kOcarinaSongButtonsSize - 1;

inline constexpr float kListTop = 36.0F;
inline constexpr float kRowPitch = 13.0F;
inline constexpr float kRowLeft = 10.0F;
inline constexpr float kDotLeft = 16.0F;
inline constexpr float kNameLeft = 27.0F;
inline constexpr float kNotesLeft = 141.0F;
inline constexpr float kListTextSize = 9.0F;
inline constexpr float kRuleX = 228.0F;
inline constexpr float kDetailLeft = 236.0F;
inline constexpr float kTitleMiddle = 44.0F;
inline constexpr float kTitleSize = 13.0F;
inline constexpr float kFromMiddle = 58.0F;
inline constexpr float kFromSize = 8.0F;
inline constexpr float kStaffTop = 66.0F;
inline constexpr float kStaffWidth = 150.0F;
inline constexpr float kStaffNotesLeft = 14.0F;
inline constexpr float kStaffNotePitch = 17.0F;
inline constexpr float kStaffNoteSize = 9.0F;
inline constexpr float kStaffColouredSize = 13.0F;
inline constexpr float kListColouredSize = 11.0F;
inline constexpr float kDoesTop = 104.0F;
inline constexpr float kDoesSize = 9.0F;
inline constexpr float kSlotsTop = 148.0F;
// X plays from the menus, where A takes a song; A plays from the list a slot opened in play.
inline constexpr MenuPrompt kPlay{kMenuTextButtonX, kMenuTextPlay, kButtonX};
inline constexpr MenuPrompt kPlayListed{kMenuTextButtonA, kMenuTextPlay, kButtonA};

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
// A learned song asked for: the tab closes once the button is let go, so play does not take the
// press.
constinit bool playing = false;
// Opened by a slot in play, to play a song from.
constinit bool listed = false;
// The cursor's song is taken, waiting for the slot's button that assigns it.
constinit bool taken = false;
// The Gear screen shows this tab.
constinit bool shown = false;

const uint8_t *save() {
  return reinterpret_cast<const uint8_t *>(kCommonData) + kCommonSave;
}

uint8_t ocarina() {
  return guest::read<uint8_t>(save(), kSaveItems + kSlotOcarina);
}

bool learned(uint32_t entry) {
  return songs::learnedRow(save(), entry) != songs::kNoRow;
}

// A learned song, or the song list and the ocarina once it is had.
bool available(uint32_t entry) {
  if (entry == songs::kSongList || entry == songs::kOcarina) {
    return ocarina() != kItemNone;
  }
  return learned(entry);
}

bool playable(uint32_t entry) {
  return entry != songs::kSongList && available(entry);
}

const MenuPrompt &prompt() {
  return listed ? kPlayListed : kPlay;
}

// Nothing presses a note on touch, so it has its colour instead.
bool byTouch() {
  return static_cast<HostDevice>(slotLink().device) == HostDevice::Touch;
}

void drawStaff(MenuCanvas &canvas, uint32_t row) {
  canvas.piece(kAtlasStaff, kDetailLeft, kStaffTop, kStaffWidth, kAtlasStaff.height);
  const uint8_t *buttons = songs::buttons(row);
  const uint32_t count = buttons[0] < kMostNotes ? buttons[0] : kMostNotes;
  const float bottom =
      kStaffTop + kMenuStaffTop + kMenuStaffGap * static_cast<float>(kSongNotes - 1);
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t note = buttons[1 + i];
    if (byTouch()) {
      const float height = kMenuStaffGap * static_cast<float>(note);
      drawColouredNote(canvas, kAtlasNote, note,
                       kDetailLeft + kStaffNotesLeft + kStaffNotePitch * static_cast<float>(i),
                       bottom - height - kStaffColouredSize * (kNoteHead - 0.5F),
                       kStaffColouredSize);
      continue;
    }
    canvas.text(texts.staff[i], kMenuTextSongNotesPitch + note,
                kDetailLeft + kStaffNotesLeft + kStaffNotePitch * static_cast<float>(i),
                bottom - kMenuStaffGap * static_cast<float>(note), Align::Centre, kStaffNoteSize,
                Ink::Dark);
  }
}

} // namespace

bool songMenuUp() {
  return shown && screens::active() == screens::at(kUiScreenGear);
}

int32_t songMenuEntry() {
  if (!songMenuUp() || !available(kRows[cursor])) {
    return -1;
  }
  return static_cast<int32_t>(kRows[cursor]);
}

bool songRowKnown(int32_t row) {
  return available(kRows[row]);
}

int32_t songRowName(int32_t row) {
  return !available(kRows[row])           ? kMenuTextUnknown
         : kRows[row] == songs::kSongList ? kMenuTextSongList
         : kRows[row] == songs::kOcarina  ? kMenuTextItemName + ocarina()
                                          : kMenuTextSongName + row;
}

const uint8_t *songRowNotes(int32_t row) {
  return learned(kRows[row]) ? songs::buttons(songs::learnedRow(save(), kRows[row])) : nullptr;
}

void placeSongCursor(int32_t row) {
  taken = taken && row == cursor;
  cursor = row;
}

bool songMenuPlays() {
  return playable(kRows[cursor]);
}

bool songMenuListed() {
  return listed && songMenuUp();
}

bool songTaken() {
  return taken;
}

void dropSong() {
  taken = false;
}

void showSongs(bool songs) {
  shown = songs;
  listed = false;
  taken = false;
}

void openSongList() {
  shown = true;
  listed = true;
  screens::change(kUiScreenGear);
}

void updateSongMenu(uint8_t *play) {
  if (screens::active() != screens::at(kUiScreenGear)) {
    shown = false;
    taken = false;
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
    taken = false;
  }
  const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed);
  // The cursor moves on while its direction is held.
  const uint32_t moved = pressed | guest::read<uint32_t>(play, kPlayInputPressed2);
  uint32_t kept = kButtonB | kButtonL | kButtonR;
  if (taken) {
    taken = (pressed & (kButtonA | kButtonB)) == 0;
    kept &= ~kButtonB;
  } else {
    if ((moved & kPadMenuUp) != 0 && cursor > 0) {
      --cursor;
    } else if ((moved & kPadMenuDown) != 0 && cursor + 1 < kRowCount) {
      ++cursor;
    }
    taken = !listed && (pressed & kButtonA) != 0 && available(kRows[cursor]);
    playing = playing || ((pressed & prompt().button) != 0 && playable(kRows[cursor]));
  }
  if (playing && (guest::read<uint32_t>(play, kPlayInputHeld) & prompt().button) == 0) {
    playing = false;
    playSongFromMenu(kRows[cursor]);
    screens::change(kUiScreenMain);
  }
  // The Gear screen sees only what leaves the tab.
  guest::write(play, kPlayInputPressed, guest::read<uint32_t>(play, kPlayInputPressed) & kept);
  guest::write(play, kPlayInputPressed2, guest::read<uint32_t>(play, kPlayInputPressed2) & kept);
}

void drawSongMenu(void *manager) {
  MenuCanvas &canvas =
      beginAssignMenu(manager, MenuTab::Songs, taken, !listed && available(kRows[cursor]),
                      playable(kRows[cursor]) ? &prompt() : nullptr);
  for (int32_t i = 0; i < kRowCount; ++i) {
    const uint32_t entry = kRows[i];
    const float top = kListTop + kRowPitch * static_cast<float>(i);
    const float middle = top + kAtlasRowOn.height / 2.0F;
    if (i == cursor) {
      canvas.piece(kAtlasRowOn, kRowLeft, top);
    }
    const bool known = available(entry);
    canvas.piece(known ? kAtlasDotOn : kAtlasDotOff, kDotLeft, middle - kAtlasDotOn.height / 2.0F);
    canvas.text(texts.names[i], songRowName(i), kNameLeft, middle, Align::Left, kListTextSize,
                known ? Ink::Dark : Ink::Faded);
    if (learned(entry) && byTouch()) {
      drawColouredSong(canvas, kAtlasNote, songs::buttons(songs::learnedRow(save(), entry)),
                       kNotesLeft, middle, kListColouredSize);
    } else if (learned(entry)) {
      canvas.text(texts.notes[i], kMenuTextSongNotes + static_cast<int32_t>(entry), kNotesLeft,
                  middle, Align::Left, kListTextSize, Ink::Dark);
    }
  }
  drawMenuRule(canvas, kRuleX);
  const uint32_t entry = kRows[cursor];
  int32_t song = 0;
  if (entry == songs::kSongList) {
    if (available(entry)) {
      song = static_cast<int32_t>(entry) + 1;
      canvas.text(texts.title, kMenuTextSongList, kDetailLeft, kTitleMiddle, Align::Left,
                  kTitleSize, Ink::Dark);
      canvas.text(texts.does, kMenuTextSongListDoes, kDetailLeft, kStaffTop, Align::Left, kDoesSize,
                  Ink::Dark);
    }
  } else if (entry == songs::kOcarina) {
    if (available(entry)) {
      song = static_cast<int32_t>(entry) + 1;
      canvas.text(texts.title, songRowName(cursor), kDetailLeft, kTitleMiddle, Align::Left,
                  kTitleSize, Ink::Dark);
      canvas.text(texts.does, kMenuTextItemDescription + ocarina(), kDetailLeft, kStaffTop,
                  Align::Left, kDoesSize, Ink::Dark);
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
