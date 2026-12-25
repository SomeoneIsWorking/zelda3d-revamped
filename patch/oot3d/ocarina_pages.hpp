// The ocarina's two pages on the top screen: our buttons over The One Screen's copy of them, and a
// song played straight from the song list (ocarina_pages.cpp).
#pragma once

#include "ocarina_touch.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// Once the item screen is built (slot_column.cpp buildSlotColumn), from the slots' sheet.
void buildOcarinaButtons(void *slotSheet);
// The song list's own quad under a point of the top screen, in the page's pixels: its Quit, or a
// point of nothing for Play, which the page has not. Whether one is there.
bool songListButton(float topX, float topY, StylusPoint &page);
// The song the list has on show, from QUEST_SONG_MINUET; -1 for none or one not learned.
int32_t songOnShow();
// Whether the song list is being turned to the page that plays for a song asked for there.
bool songListTurns();

} // namespace z3dmods::oot3d
