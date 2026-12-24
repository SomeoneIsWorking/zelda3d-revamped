#include "song_player.hpp"

#include "../common/guest.hpp"
#include "../common/heard_songs.hpp"
#include "../common/song_sequence.hpp"
#include "ocarina_touch.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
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

void playSong(uint8_t song) {
  if (song < kSongCount) {
    sequence.play(songNotes(song));
  }
}

// Called by PadMgr_RequestPadData where it has the pad word its note mapping reads (hooks.s): the
// song's next notes, and the note a finger holds.
uint32_t nextSongNotes() {
  const bool ready = guest::read<int32_t>(kOcarinaScreenState) == kOcarinaScreenPlay &&
                     guest::read<uint8_t>(kAudioOcarinaInputEnabled) == 1;
  playHeardSong(sequence, ready,
                {.table = kOcarinaSongButtons,
                 .rowSize = kOcarinaSongButtonsSize,
                 .learned = ready ? learnedRows() : 0,
                 .grave = 0});
  return sequence.next(ready, kNoteButtons) | touchedNote();
}

} // namespace z3dmods::oot3d
