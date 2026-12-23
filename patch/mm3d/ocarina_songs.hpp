// The ocarina's songs (decomp docs/ocarina.md): a song list entry's row of the song table, once
// learned, and the row's notes.
#pragma once

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d::songs {

inline constexpr uint32_t kNoRow = UINT32_MAX;
// The Song of Time's row of the song table.
inline constexpr uint32_t kSongOfTime = 6;
// The entry after the song list's songs: the list itself, which a slot opens.
inline constexpr uint32_t kSongList = kOcarinaListSongCount;

// A song list entry's row of the song table, or kNoRow for one the player cannot play.
inline uint32_t learnedRow(const uint8_t *save, uint32_t entry) {
  if (entry >= kOcarinaListSongCount) {
    return kNoRow;
  }
  const uint32_t row = guest::read<uint8_t>(kOcarinaListSongs + entry) - kOcarinaListSongBase;
  const uint32_t learned = guest::read<uint32_t>(save, kSaveQuestItems);
  // The two songs after the quest's twelve are the Song of Time played another way; then the
  // Goron Lullaby's intro.
  uint32_t bit = 0;
  if (row < kQuestSongCount) {
    bit = kQuestSongFirst + row;
  } else if (row < kQuestSongCount + 2) {
    bit = kQuestSongFirst + kSongOfTime;
  } else if (row == kQuestSongCount + 2) {
    bit = kQuestSongLullabyIntro;
  } else {
    return kNoRow;
  }
  return (learned >> bit) & 1U ? row : kNoRow;
}

// The song table's rows the player has learned, bit n for row n.
inline uint32_t learnedRows(const uint8_t *save) {
  uint32_t rows = 0;
  for (uint32_t entry = 0; entry < kOcarinaListSongCount; ++entry) {
    if (const uint32_t row = learnedRow(save, entry); row != kNoRow) {
      rows |= 1U << row;
    }
  }
  return rows;
}

// The row's notes: a count, then each note from 0 (L) to 4 (A).
inline const uint8_t *buttons(uint32_t row) {
  return reinterpret_cast<const uint8_t *>(kOcarinaSongButtons + row * kOcarinaSongButtonsSize);
}

} // namespace z3dmods::mm3d::songs
