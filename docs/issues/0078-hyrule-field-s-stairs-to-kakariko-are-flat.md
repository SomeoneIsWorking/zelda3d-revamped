---
id: 0078
title: "Hyrule Field's stairs to Kakariko are flat"
status: resolved
symptom: "stairs without steps from Hyrule Field up to Kakariko"
state_items: S011
tags: oot3d,stairs
created: 2026-12-18
updated: 2026-12-22
---

# Hyrule Field's stairs to Kakariko are flat

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-212054`.

The long flight at the north east of Hyrule Field, "Stone medium" chosen, is still the painted ramp. S011 was recorded as verified; this flight is not covered.

## Cause

The set took a flight by its texture's name, `kaidan`. Hyrule Field's is `s00_step_01`; six more names were missed the same way.

## Fix (2026-12-22)

Stepped too now: Hyrule Field, the Sacred Forest Meadow (`sp5_step_01`), the Forest Temple and its boss room (`frs_step_01`, `_02`, `frsboss_step_01`), the Spirit Temple (`dg06_stair_01`, `_01s`) and the graveyard's race tomb (`rm_grav_kdan_01`). What they needed of `stairs.py` and `stairs_stone.py`:

- Shapes drawn unlit have no normals; none are written for them.
- A flight that narrows or bends (Hyrule Field) keeps its paint and is folded: the stone steps are laid out on a rectangle, which put its curb in the middle of the steps.
- On a sheet shared with other art (the Forest Temple's), the curb is read where the flight wears the sheet. MM3D's Beneath the Graveyard gains its left curb by this.
- A ramp facing down (the meadow's porch, from below) is not stairs.

Checked from the game's files: every other stepped room of both games comes out byte for byte as before; at every size the collision lists are at most 64% full (the Spirit Temple); the flights drawn offline show level steps and both curbs.

Seen in the game 2026-12-22 (harness on the Ally): Hyrule Field's flight is square steps with both curbs, Link standing on one.

Left as ramps: Death Mountain Crater's `s17_kdan_01`, where a surface just under the ramp shows through the folded steps.
