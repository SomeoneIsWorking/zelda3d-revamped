---
id: 0076
title: "The mouse does not turn the camera by a Deku Flower"
status: resolved
symptom: "the mouse camera is dead while Deku Link stands at a flower"
state_items: S012
tags: mm3d,mouse,camera
created: 2026-12-18
updated: 2026-12-22
---

# The mouse does not turn the camera by a Deku Flower

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211522`.

Deku Link on the Deku Flower ledge, A reading Jump.

## Cause and fix
While Deku Link is on a Deku Flower (flags3 0x100) `Player_Update` puts the flower's own camera mode
over the free camera, so neither the C-stick nor the mouse turns it (decomp docs/camera.md "The mode
the player asks for"). That one store is gone (`.patch.flower_camera`, `patch/mm3d/hooks.s`): the
flower's camera is what the game shows until the mouse or the stick turns it.

Checked with the installed and the new patch's code run over the report's own state, the camera
mode the player asks for: with the mouse still 15, the flower's, in both; with a mouse turn
15 before and 31, the free camera, after; with the free camera already on 15 before and 31
after. Not yet seen in a running game.
