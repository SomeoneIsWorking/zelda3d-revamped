// Clock Town walked through (docs/plans/0176-area-changes.md): its sections are still scenes of
// their own, but the way from one into the next shows no fade, plays no walk and keeps Link's speed
// and the camera.
#pragma once

namespace z3dmods::mm3d {

// Around the game's update.
void beforeTownWalk(void *play);
void afterTownWalk(void *play);

} // namespace z3dmods::mm3d
