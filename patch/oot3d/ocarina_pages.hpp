// The ocarina out in play, whose screen the app draws (ocarina_pages.cpp).
#pragma once

#include "slot_link.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// Whether the game has its ocarina screen up.
bool ocarinaOut();
// Who plays it, for the app's screen.
OcarinaState ocarinaState(void *play);
// Before the game's Play_Update: the pad while it is out.
void updateOcarinaPad(void *play);
// The pad's buttons as the ocarina takes them: B is the note the game has on A, and A its B.
uint32_t asNotes(uint32_t pad);

} // namespace z3dmods::oot3d
