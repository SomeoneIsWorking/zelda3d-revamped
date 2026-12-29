// The Ocarina screen on the top screen (ocarina_screen.cpp): a song played straight from its song
// list.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Input_ReadTouch's stylus while the Ocarina screen is up, in top-screen pixels
// (top_touch_screen.cpp readTouch).
void readOcarinaTouch(const void *status);
// Whether the page takes notes, or the song list is up: neither while one turns to the other.
bool ocarinaPlays(const uint8_t *screen);
bool ocarinaSongList(const uint8_t *screen);
// Once an update of play on the song list, whose song on show is `learned`: whether the player had
// it played, by A, a press on the prompt or one on the song already on show. The page then turns to
// the one that takes notes.
bool songListPlayed(void *play, uint8_t *screen, bool learned);

// Start or Select turns between "Play your instrument", while it takes any song, and the song list.
void turnOcarinaPage(uint8_t *screen, bool freePlay);

} // namespace z3dmods::mm3d
