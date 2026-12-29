// A song's playing back over again, left out where it only holds the player up: the Elegy of
// Emptiness and the Song of Soaring are played back the first time in a session, and after that
// what they do starts at once, their names not told again either.
#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Message_UpdateOcarina, from hooks.s.
void updateOcarinaGame(void *messages);

namespace {

constinit uint32_t playedBack = 0; // a bit a song

bool leaveOut(uint32_t song) {
  if (song != kSongElegy && song != kSongSoaring) {
    return false;
  }
  const uint32_t bit = 1U << song;
  const bool before = (playedBack & bit) != 0;
  playedBack |= bit;
  return before;
}

} // namespace

// Message_UpdateOcarina, overridden (hooks.s): the mode that starts the playback is passed over to
// the one that ends it, with what the first tells the play state.
void updateOcarina(void *messages) {
  if (guest::read<uint32_t>(messages, kMessageOcarinaMode) == kOcarinaModePlayBack) {
    auto *play = guest::read<void *>(messages, kMessagePlay);
    const auto song = guest::read<uint16_t>(play, kPlayOcarinaSong);
    if (song == kSongTime) {
      songOfTimePlayed();
    }
    if (leaveOut(song)) {
      const auto action = guest::read<uint16_t>(play, kPlayOcarinaAction);
      if (action == kOcarinaActionFree) {
        guest::write<uint16_t>(play, kPlayOcarinaAction, kOcarinaActionFreeDone);
      } else if (action == kOcarinaActionFree2) {
        guest::write<uint16_t>(play, kPlayOcarinaAction, kOcarinaActionFree2Done);
      }
      guest::write<uint16_t>(play, kPlayOcarinaMode, kPlayOcarinaModeActive);
      guest::write<uint32_t>(messages, kMessageOcarinaMode, kOcarinaModePlayedBack);
    }
  }
  updateOcarinaGame(messages);
}

} // namespace z3dmods::mm3d
