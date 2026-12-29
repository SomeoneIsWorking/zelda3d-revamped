// The ocarina's two pages on the top screen: our buttons beside them, the pad on them, and a song
// played straight from the song list (ocarina_pages.cpp).
#pragma once

#include "ocarina_touch.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// Once the item screen is built (slot_column.cpp buildSlotColumn), from our prompts' sheet.
void buildOcarinaButtons(void *promptSheet);
// The song list's own quad under a point of the top screen, in the page's pixels: its Quit, or a
// point of nothing for Play, which the page has not. Whether one is there.
bool songListButton(float topX, float topY, StylusPoint &page);
// The song the list has on show, from QUEST_SONG_MINUET; -1 for none or one not learned.
int32_t songOnShow();
// Whether a page is being turned to the other with no stylus on its button.
bool ocarinaPageTurns();
// Before the game's Play_Update: the pad on the page that is up.
void updateOcarinaPages(void *play);
// The pad's buttons as the ocarina takes them: B is the note the game has on A, and A its B.
uint32_t asNotes(uint32_t pad);

} // namespace z3dmods::oot3d
