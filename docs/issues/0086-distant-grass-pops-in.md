---
id: 0086
title: "Distant grass pops in"
status: investigating
symptom: "the lawn's far edge appears abruptly"
state_items: S014
tags: oot3d,lawn
created: 2026-12-18
updated: 2026-12-22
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

Left: seeing it in the game, and the cost measured on the Ally.
