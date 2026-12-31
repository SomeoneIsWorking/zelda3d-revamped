// How the pages of the menus' room (../common/menu_room.hpp) reach the touch screen: a layout's
// matrix set before what stands on a wall is drawn, and the one projection every wall is seen
// through (one_screen.cpp).
#pragma once

#include "../common/menu_room.hpp"
#include "game.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The walls in the order the room turns to the right.
enum class RoomPage : uint8_t { Items, Map, Quest, Equipment };

// The matrices are for the touch screen's pixels, whose left edge is kWideMargin in the canvas.
using PauseRoom = MenuRoom<RoomPage, static_cast<int>(kWideMargin)>;

// While one lives, every object of the menus that is drawn, the game's own too, stands on `wall`;
// null for flat.
class OnWall {
public:
  explicit OnWall(const WallMatrix *wall);
  ~OnWall();
  OnWall(const OnWall &) = delete;
  OnWall &operator=(const OnWall &) = delete;
  OnWall(OnWall &&) = delete;
  OnWall &operator=(OnWall &&) = delete;
};

// MenuBackdrop_Draw, overridden: each of the menus' objects drawn, on the wall it stands on.
void drawMenuObject(void *object);

// Gives the touch screen's projection, 4 by 4 by rows, the room's depth.
void roomProjection(float *projection);

} // namespace z3dmods::oot3d
