// Songs the app hears the player hum, whistle or play (app/src/ocarina_listener.hpp): what it may
// listen for goes out while the ocarina takes notes, and a song it heard is played on the ocarina.
#pragma once

#include "slot_link.hpp"
#include "song_sequence.hpp"

#include <stdint.h>

namespace z3dmods {

struct HeardSongs {
  // The game's song table and the bytes of a row: a count, then that many note numbers.
  uint32_t table;
  uint32_t rowSize;
  // The rows the player has learned, bit n for row n, and those that do something not undone.
  uint32_t learned;
  uint32_t grave;
};

// Once a pad update, before the sequence's next notes. `ready` is whether the ocarina is out and
// takes notes.
inline void playHeardSong(SongSequence &sequence, bool ready, const HeardSongs &songs) {
  volatile SlotLink &link = slotLink();
  const bool listens = ready && !sequence.playing();
  const uint32_t heard = link.heard_song;
  if (heard != 0) {
    link.heard_song = 0;
    if (listens && ((songs.learned >> (heard - 1)) & 1U) != 0) {
      sequence.play(reinterpret_cast<const uint8_t *>(songs.table + (heard - 1) * songs.rowSize));
    }
  }
  link.song_table = songs.table;
  link.grave_songs = songs.grave;
  link.learned_songs = listens && !sequence.playing() ? songs.learned : 0;
}

} // namespace z3dmods
