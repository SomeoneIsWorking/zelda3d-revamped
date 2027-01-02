// The next section's people and things fading in once Link is over the line
// (docs/plans/0176-area-changes.md), by the game's own fade of an actor: see-through with its
// shadow, as it does for those who come into view from far away (decomp/mm3d docs/actors.md
// "Fading").
#pragma once

namespace z3dmods::mm3d {

// While only those who came along with Link are left: whoever is started after this fades in.
void beginTownFade(void *play);
// After each update of the game's, before its draw.
void stepTownFade(void *play);

// Actor_Draw, overridden (hooks.s).
void drawActor(void *play, void *actor);

// The blending a material is drawn with, in place of `blend`, its own (hooks.s). `blends`: it does
// so by itself.
const void *materialBlend(bool blends, const void *blend, const void *drawer);

} // namespace z3dmods::mm3d
