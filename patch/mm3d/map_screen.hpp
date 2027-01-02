// The Map screen on the top screen (map_screen.cpp).
#pragma once

#include <stddef.h>

#include "pause_menu.hpp"

namespace z3dmods::mm3d {

// Whether the Map screen is the Song of Soaring's, up to choose where to: no tab of the menus.
bool soaring();
// Whether it waits for a statue to be chosen and not for the answer to whether to soar there.
bool soarChoosing();

// Whether A is to be pressed for the map, once: the statue that is chosen was tapped again, or the
// question has its answer.
bool takeSoarPress();
void pressSoaring();

// Whether the Map screen shows a place of several floors, a dungeon: its local map is the page's
// main part (minimap.cpp).
bool mapHasFloors();

// What the single-screen Map tab shows, as X switches it: in a dungeon its floors alone, on paper,
// or Termina alone; elsewhere both maps, the game's way.
enum class MapView : unsigned char { Both, Floors, Termina };
MapView mapView();

// The prompts of the map itself, into `prompts`: how many.
size_t mapPagePrompts(MenuPrompt *prompts);

} // namespace z3dmods::mm3d
