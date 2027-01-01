// Clock Town's sections as scenes ready beside each other (docs/plans/0176-area-changes.md): as the
// game starts a scene of the town, the files of the others are read and their ground is made too.
// Link walks over into one by what the game keeps of a scene being changed for what it would be
// after the start of the next one, in one update and with nothing to wait for.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// A section's scene, by an entrance into it.
uint32_t sceneOf(uint16_t entrance);

// As the game makes a town scene's ground: the other sections are read and made ready.
void prepareTownScenes(void *play);
// After the play state's end.
void freeTownScenes();
// Whether the town is walked through in this play: an ordinary one, with every section ready.
bool townScenesReady();

// Starts what moves by itself in a room of the section of `entrance`, by its own scene's archive.
void animateTownRoom(void *play, void *room, uint16_t entrance);

// The section's people go; Link, what he holds and who follows him stay.
void leaveTownPeople(void *play);
// The section of `entrance` in place of the one in play, and its room's people with it. The rooms
// have changed places already (town_rooms.hpp).
void enterTownScene(void *play, uint16_t entrance);

} // namespace z3dmods::mm3d
