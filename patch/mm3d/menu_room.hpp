// How the pages of the menus' room (../common/menu_room.hpp) reach the top screen: the layouts are
// drawn one after another through one view and one projection (decomp docs/ui.md "The layouts'
// camera"), and those that stand on a wall through the wall's, which divides by the depth.
#pragma once

#include "../common/menu_room.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The walls in the order the room turns to the right.
enum class RoomPage : uint8_t { Items, Map, Quest, Masks };

using PauseRoom = MenuRoom<RoomPage, 0>;

// Forgets the frame before's walls.
void clearWalls();
// `layout`, and what its queue draws after it, stands on `wall`, or lies flat with null.
void standFrom(const void *layout, const WallMatrix *wall);

// Before a queue is drawn, which sets the flat view and projection.
void startWallQueue();
// LayoutRenderer_DrawLayout overridden (hooks.s): the wall it stands on set first.
void drawMenuLayout(void *renderer, const void *layout);

} // namespace z3dmods::mm3d
