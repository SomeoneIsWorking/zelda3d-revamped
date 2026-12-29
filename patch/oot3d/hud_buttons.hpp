// The pad on the buttons of the touch screen's HUD (hud_buttons.cpp).
#pragma once

#include "pause_quads.hpp"

namespace z3dmods::oot3d {

// Before the game's Play_Update: the presses that open a screen, View or the ocarina.
void updateHudButtons(void *play);
// Whether the pad answers Touch_InRect's question for one of the buttons, in the phase.
bool hudButtonAnswers(const Rect &asked, int phase);

} // namespace z3dmods::oot3d
