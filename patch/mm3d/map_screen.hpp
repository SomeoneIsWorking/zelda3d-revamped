// The Map screen on the top screen (map_screen.cpp).
#pragma once

namespace z3dmods::mm3d {

// Whether the Map screen is the Song of Soaring's, up to choose where to: no tab of the menus.
bool soaring();

// Whether the Map screen shows a place of several floors, a dungeon: its local map is the page's
// main part (minimap.cpp).
bool mapHasFloors();

} // namespace z3dmods::mm3d
