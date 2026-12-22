---
id: 0072
title: "A skipped cutscene leaves the game stuck in the dark"
status: resolved
symptom: "softlock after Start: Deku Link in a black place, nothing more happens"
state_items: S010
tags: mm3d,cutscene-skip,softlock
created: 2026-12-18
updated: 2026-12-22
---

# A skipped cutscene leaves the game stuck in the dark

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211714`.

Deku Link stands in blackness beside one lit wall and the game cannot go on.

Root cause: the skip's one tick for a whole scene (issue 0071). `kaiten.jdb` walks Link down the
turning corridor, from z -2250 to -655, by speed: the distance left over the frames left. With one
frame left he went the whole way in one tick and through the wall: in the state he stands at
x -54, z -655, where the cue ends at x 0. The script has ended, he is free, and he is outside the
corridor.

Fix: the skip runs the game's whole ticks, undrawn, until the script ends, instead of its interpreter
alone (docs/plans/cutscene-skip.md, "Whole ticks"). Checked against a model of the game: a walk
driven by speed ends where watching ends it. Seen in the game 2026-12-22 (harness on the Ally):
Start 134 frames into the corridor leaves Link at x 0, z -655 in the lit room, and he walks on.
