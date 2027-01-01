// The section of Clock Town behind the passage nearest to Link, drawn where it lies
// (docs/plans/0176-area-changes.md): its room comes in as the game brings in a scene's next room, by
// a file job in the background, and stands in the play state's second room. As Link goes over into
// it the two rooms change places.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// After the game's update.
void updateTownRooms(void *play);
// Whether the room of the section of `entrance` is in, and its objects.
bool townRoomReady(uint16_t entrance);
// The next room in play and the one in play next, `back` being an entrance into that one.
void swapTownRooms(void *play, uint16_t back, uint16_t entrance);
// Once over: the objects only the section left has are read again, for the way back.
void askForLastSection(void *play);

} // namespace z3dmods::mm3d
