// The section of Clock Town behind the passage nearest to Link, drawn where it lies
// (docs/plans/0176-area-changes.md): its room comes in as the game brings in a scene's next room, by
// a file job in the background, and stands in the play state's second room. Only drawn: a
// section's ground and people are there once Link walks over into it.
#pragma once

namespace z3dmods::mm3d {

// After the game's update.
void updateTownRooms(void *play);

} // namespace z3dmods::mm3d
