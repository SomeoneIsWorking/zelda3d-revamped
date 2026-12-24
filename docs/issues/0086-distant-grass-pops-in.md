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
smaller runs of cells.

Measured before and after, 2026-12-23 (Ally, 5x, Hyrule Field at noon, the same 960 vblanks' walk, unpaced, no
frame interpolation; the core with this change against the same core without it, two runs a side, each alone on
the machine). Counts repeat exactly, or nearly so:

| | before | after | change | spread between runs |
|---|---|---|---|---|
| lawn vertex shader runs | 219.7 M | 234.6 M | +6.8 % | 0 |
| lawn pixel shader runs | 2021.7 M | 1676.1 M | -17.1 % | 0 |
| lawn draw calls, median of a lawn draw | 27 | 161 | x6 | 0 |
| Vulkan worker, instructions a vblank | 347.9 k | 379.1 k | +9.0 % | 0 |
| game thread, instructions a vblank | 18.39 M | 18.50 M | +0.6 % | 0.5 % |
| lawn's time on the graphics processor | 364, 468 ms | 338, 497 ms | none found | 25 %, 38 % |
| whole graphics time a vblank | 2.91, 3.09 ms | 2.86, 3.22 ms | none found | 6 %, 12 % |

The longer grass costs no noticeable part of the frame: the lawn is 12 to 16 % of the graphics time in both, and the
walk ran at more than four times real time.

The same walk with frame interpolation on, 2026-12-24 (the lawn is then drawn for each in-between too, so twice as often):

| | before | after | change | spread between runs |
|---|---|---|---|---|
| lawn vertex shader runs | 439.0 M | 468.8 M | +6.8 % | 0 |
| lawn pixel shader runs | 4039.5 M | 3358.2 M | -16.9 % | 0 |
| Vulkan worker, instructions a vblank | 686.4 k | 748.3 k | +9.0 % | 0.2 % |
| game thread, instructions a vblank | 29.22 M | 29.22 M | none found | 0.05 % |
| lawn's time on the graphics processor | 1021, 977 ms | 819, 759 ms | -21 % | 4 %, 8 % |
| whole graphics time a vblank | 6.68, 6.59 ms | 6.33, 6.79 ms | none found | 1 %, 7 % |

So interpolation does not make the longer grass dearer: the lawn itself is cheaper, since fewer pixels are shaded.

The meter was checked: the lawn drawn twice on purpose reads as exactly twice the vertex and pixel runs, 999 ms of
the lawn's time and 3.65 ms a vblank.
