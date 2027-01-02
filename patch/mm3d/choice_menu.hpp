// The choices a talk or a song asks for, which the game shows on the touch screen: an item, a mask
// or the pictograph for a person, in the single-screen menus' look, and the hour the Song of Double
// Time skips to, the game's own page.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Whether one of the menus' choices is up and takes the pad: its page waits for the talk's box.
bool choiceUp();

// A click on a cell puts the game's cursor there, before the screen's update.
void clickChoice();

// The screens' draws' queueing of their pages (layout_draws.cpp).
void drawPresentItem(void *manager, void *layout, int32_t queue, int32_t order);
void drawPresentMask(void *manager, void *layout, int32_t queue, int32_t order);
void drawPresentPhoto(void *manager, void *layout, int32_t queue, int32_t order);
// A touch on the page of the hours, across the top screen, as the game's own page has it.
void readLapTimeTouch(void *status);
void drawLapTime(void *manager, void *layout, int32_t queue, int32_t order);

} // namespace z3dmods::mm3d
