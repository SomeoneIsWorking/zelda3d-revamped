// The minimap's place on the picture: the bottom right corner, where the game's own A button
// was, or by touch under the hearts; the game has it at the left, under the rupees.
#pragma once

#include "../common/view.hpp"

namespace z3dmods::oot3d {

// How far the map on show, and the markers on it, are moved from the game's place.
Shift minimapShift();

} // namespace z3dmods::oot3d
