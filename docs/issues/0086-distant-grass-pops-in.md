---
id: 0086
title: "Distant grass pops in"
status: resolved
symptom: "the lawn's far edge appears abruptly"
state_items: S014
tags: oot3d,lawn
created: 2026-12-18
updated: 2026-12-23
---

# Distant grass pops in

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-212941`.

Expected: distant grass fades in, with sparser, cheaper grass further away.

Cause: the core drew every blade of a tuft within 450 units of the eye, half within 900, a quarter
within 1500 and none past that, a cell of tufts at a time, so whole cells of grass changed at each
distance and the lawn ended at a line.

Fix (core `0bb145f08`, `LawnFalloff` in `video_core/lawn.h`): all blades to 370 units, then a share
that falls with the distance squared, down to none at 2600. Each blade has a distance of its own to
go at and shrinks into its tuft's root over the last 30 % of the way there; the blades left spread and
widen, up to twice, so the ground stays covered.

Cost, reckoned from the scene's tufts and the old and new rules, not measured in the game: blades a
draw 177k to 189k at p50 and 231k to 249k at p99; draws 36 to 175 at p50, 51 to 238 at p99.

Seen in the game 2026-12-23 (Ally, OoT3D, 3x, eight seconds' walk from the castle's gate into Hyrule Field at night): in six
frames of it the grass runs on to the hills with no edge, thinner with the distance. Over its last three seconds, every
second frame compared with the next, 1.6 % of the far field's pixels change clearly at the median and 3.2 % at most, so
nothing in it comes at once.

Cost there: 169k blades and 184 draws a lawn draw at the median, 187k and 186 at most in the busiest log, by the
core's own count. The blades are what was reckoned and about the old rule's; the draws are five times as many, from
smaller runs of cells. The same Ally ran the input tests at 52 to 60 frames a second with other builds beside them; the time the lawn itself
takes was not measured.
