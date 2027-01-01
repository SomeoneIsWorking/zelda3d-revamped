// The game on one screen: its touch screen's pages drawn over the top screen's picture
// (one_screen.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

// Whether a page of the touch screen's takes the whole picture.
bool wholePageUp();

// Before file select or a dialog is drawn: its BACK in the view's corner, whose shape may have
// changed.
void followFileChooseBack();
void followDialogBack();

} // namespace z3dmods::oot3d
