#include "song_player.hpp"

#include "../common/guest.hpp"
#include "../common/heard_songs.hpp"
#include "../common/song_sequence.hpp"
#include "ocarina_pages.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's OcarinaScreen_IsNoteTouched, from hooks.s.
int32_t noteTouchedGame();

namespace {

// gOcarinaSongButtons' row of each song: the warp songs are in quest order, the rest are not.
constexpr uint8_t kSongRows[kSongCount] = {0, 1, 2, 3, 4, 5, 8, 7, 6, 9, 10, 11};
constexpr uint32_t kNoteButtons[kSongNotes] = {kButtonL, kButtonR, kButtonY, kButtonX, kButtonA};

constinit SongSequence sequence;

// The song table's rows the player has learned.
uint32_t learnedRows() {
  const uint32_t items =
      guest::read<uint32_t>(kSaveContext + kSaveInventory + kInventoryQuestItems);
  uint32_t rows = 0;
  for (uint32_t song = 0; song < kSongCount; ++song) {
    if (((items >> (kQuestSongMinuet + song)) & 1U) != 0) {
      rows |= 1U << kSongRows[song];
    }
  }
  return rows;
}

} // namespace

const uint8_t *songNotes(uint8_t song) {
  return reinterpret_cast<const uint8_t *>(kOcarinaSongButtons +
                                           kSongRows[song] * kOcarinaSongButtonsSize);
}

uint8_t songOfRow(uint32_t row) {
  uint8_t song = 0;
  while (song < kSongCount && kSongRows[song] != row) {
    ++song;
  }
  return song;
}

void playSong(uint8_t song) {
  if (song < kSongCount) {
    sequence.play(songNotes(song));
  }
}

namespace {

// The song's next notes.
uint32_t nextSongNotes() {
  const bool ready = guest::read<int32_t>(kOcarinaScreenState) == kOcarinaScreenPlay &&
                     guest::read<uint8_t>(kAudioOcarinaInputEnabled) == 1;
  playHeardSong(sequence, ready,
                {.table = kOcarinaSongButtons,
                 .rowSize = kOcarinaSongButtonsSize,
                 .learned = ready ? learnedRows() : 0,
                 .grave = 0});
  return sequence.next(ready, kNoteButtons);
}

} // namespace

// OcarinaScreen_IsNoteTouched, overridden: PadMgr_RequestPadData asks before it takes the screen's
// note in place of the pad's word, always so here, and again to let the stick bend the note.
int32_t isNoteTouched() {
  const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
  if (caller == kPadMgrRequestPadData + kPadMgrNoteTouchedCall + 4) {
    return 1;
  }
  return noteTouchedGame();
}

// OcarinaScreen_GetNote, overridden: the notes the pad holds and the song that plays itself.
uint32_t ocarinaNotes() {
  const uint32_t held = asNotes(guest::read<uint32_t>(kPadMgr + kPadMgrHeld)) | nextSongNotes();
  uint32_t sounding = 0;
  for (uint32_t note = 0; note < kSongNotes; ++note) {
    sounding |= (held & kNoteButtons[note]) != 0 ? 1U << note : 0;
  }
  slotLink().ocarina_notes = static_cast<uint8_t>(sounding);
  return held;
}

} // namespace z3dmods::oot3d
