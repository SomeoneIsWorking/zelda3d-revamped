---
id: 0073
title: "The mouse camera is not raw in MM3D"
status: resolved
symptom: "the mouse turns the camera with acceleration, as a stick would"
state_items: S012
tags: mm3d,mouse,camera
created: 2026-12-18
updated: 2026-12-22
---

# The mouse camera is not raw in MM3D

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211233`.

OoT3D had a like fault (0048), fixed 2026-12-08.

## Cause and fix
The mouse's turn went into the camera's target eye (`eyeNext`) and `Camera_Follow` then eased the eye
toward it, 0.2 to 0.5 of the way a tick (decomp docs/camera.md "How Camera_Follow places the eye"):
made for the C-stick, it ramps a mouse move up and lets it coast. `Camera_Follow` is now overridden
(`patch/mm3d/mouse_camera.cpp`): the turn the game's limits leave is put into the eye too, in the same
tick, and the eye is checked against walls again. The stick keeps its easing, and what the eye lags
behind for Link's own walking is still eased.

Checked with the installed and the new patch's code run over the report's own state, twelve updates
of the camera, degrees a tick:
- one move of 20 degrees: 10, 5, 2.5, 1.2, 0.6, ... before; 20, 0, 0 after;
- 4 degrees a tick for five ticks: 2, 3, 3.5, 3.7, 3.9, then 1.9, 1, 0.5 more before; 4 each and
  none more after;
- up and down, and down against the game's limit, end within a few degrees of the same place.

Not yet seen in a running game.
