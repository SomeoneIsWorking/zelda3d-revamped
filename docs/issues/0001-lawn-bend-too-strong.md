---
id: 1
title: lawn bend too strong
status: resolved
symptom: grass under Link flattens like a tank rolled over it
state_items: S007
tags: lawn,render
created: 2026-12-05
updated: 2026-12-05
---

User, 2026-12-05 (Fedora, OoT3D): "Oh and you made the grass get affected by character walking over which is what I asked for but imo the effect is too strong, looks like a tank rolling over the grass instead of child walking over it".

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
