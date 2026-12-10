---
id: 1
title: lawn bend too strong
status: resolved
symptom: grass under Link flattens like a tank rolled over it
state_items: S007
tags: lawn,render
created: 2026-12-05
updated: 2026-12-06
---

User, 2026-12-05 (Fedora, OoT3D): the grass bending under walkers is what they asked for, but
the effect is too strong: it reads as a tank rolling over the grass, not a child walking over it.

The bending is docs/plans/3d-vegetation.md "Cover the grass, sway, and bend underfoot": the patch's footstep trail (patch/oot3d/lawn_grass.cpp) and the host lawn pass (video_core/lawn.h, lawn_host).

Reproduced in Kokiri Forest (`warp:0xEE`, Link run away from the camera for 1.1 s, run `bend2`):
a strip about as wide as Link lies flat behind him and Saria flattens one around her feet.

Root cause: the fork's `glsl_shader_gen.cpp` `LawnPlace` bent every blade within 24 units of a
trail point, summed overlapping points to a full press that laid a blade 85 % over and 70 % down,
and `patch/oot3d/lawn_grass.cpp` `LawnGrass::press` pressed every foot fully, lifted or not, and let
go over 45 ticks, so each stride's points overlapped into one flat swath.

Fix: a foot presses only on its floor (`Actor.floorHeight`: fully up to 4 units over it, a planted
child foot is 3 up; none from 8, a lifted one reaches 15); a point keeps 0.8 of its press a tick,
gone in about half a second; blades within 9 units lean away by half their height and sink by 0.3,
by the strongest point instead of the sum (fork `738f29202`). Run `bend3` against `bend2`, the
same steps: the grass behind and beside Link stands and Saria leaves no flat patch. Runs `bend7on`
and `bend7off` (the same walk with no foot pressing): the blades crossing Link's boots in
`bend7off` lean clear of them in `bend7on`, and nowhere else.

Overshot (review of that fix, 2026-12-05): running across the lawn, no bend shows around Link at all;
it went from a tank to nothing. Reproduced in Kokiri Forest by day (`poke:0x587964,0080` before
`warp:0xEE`, Link runs away from the camera; run `lb-base2`): frames with and without the feet
pressing look the same.

Root cause: `patch/oot3d/lawn_grass.cpp` `LawnGrass::weight` gave a running foot little press (it
lands 3.5 to 5 units over its floor, peeked as `player+0xD4` against `player+0x84`, so mostly past the
4-unit full press), `LawnGrass::update` let a point go at 0.8 a tick (half gone in 3 ticks, before the
camera behind Link sees the spot), and the fork's `LawnPlace` leaned a blade at most half its height,
fading from the point's centre, so a blade a boot's width off leaned a quarter.

Fix: full press up to 5 units over the floor, none from 9; a point keeps 0.9 a tick (half in about
a fifth of a second, gone within a second); feet more than 450 units from the eye press nothing, so
the 16 points go to the feet in view. The fork (`fbfb3831a`) bends a blade under the sole (4 units)
fully, leaning it its height away and sinking it by half, fading out to 11 units, still by the
strongest point. A child's strides are 40 units apart running, so each step leaves its own print and
no strip. Run `lb-final` against `lb-base2`, the same run: the tufts under each planted boot fan out
and stand back up after he passes; the lawn between the steps stays up
(`scratch/lanes/lawn-bend/`).
