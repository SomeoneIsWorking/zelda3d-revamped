// The people and doors of the section Link came into on foot (docs/plans/0176-area-changes.md): a few an
// update, as starting one costs up to several ms.
#pragma once

namespace z3dmods::mm3d {

// Once the room's list is the next one in the play state. None come before the next update: what is
// in play now is still moved by the sections' offset.
void holdTownPeople(void *play);
// Before each update of the game's, which starts those handed to it.
void bringTownPeople(void *play);

} // namespace z3dmods::mm3d
