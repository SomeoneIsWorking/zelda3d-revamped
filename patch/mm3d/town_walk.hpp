// Clock Town walked through (docs/plans/0176-area-changes.md): where Link goes over a passage's line,
// the next section takes the place of this one around him in the same update.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Around the game's update.
void beforeTownWalk(void *play);
void afterTownWalk(void *play);

} // namespace z3dmods::mm3d
