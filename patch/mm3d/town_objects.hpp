// The objects of Clock Town's next section (docs/plans/0176-area-changes.md). The game keeps few
// files asked for at a time and waits with everything for a place, so the ones this section does
// not have are read ahead, a few an update, and are there as Link goes over.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Asks for what the section of a room's file has more than the one in play.
void askTownObjects(const void *play, uint8_t *roomFile);
// After each update.
void readTownObjects();
bool townObjectsRead();
// Those not given to the game are let go.
void dropTownObjects();

// Around the game's own change to a room's objects: first what both sections have is put where the
// game keeps it, then what it still wants is given.
void keepTownObjects(void *play, uint8_t *roomFile);
void giveTownObjects(void *play);

} // namespace z3dmods::mm3d
