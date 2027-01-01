// Clock Town's light from one section to the next (docs/plans/0176-area-changes.md): each has its own
// lights and fog, which would change at once as Link walks over. The game mixes the light of the
// time from a list of ours meanwhile, which goes from the one section's to the other's.
#pragma once

namespace z3dmods::mm3d {

// Before and after the next section's commands, which name its lights.
void leaveTownLight(void *play);
void enterTownLight(void *play);
// Once an update.
void stepTownLight(void *play);

} // namespace z3dmods::mm3d
