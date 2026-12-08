---
id: 0014
title: A broken frame as the inventory closes
status: resolved
symptom: closing the inventory shows the ITEMS label over the scene, pale or dark bands at the sides, the scene's left dark and right lit
state_items: S001
tags: oot3d,pause,top-screen
created: 2026-12-03
updated: 2026-12-08
---

# A broken frame as the inventory closes

User, 2026-12-03 (Fedora, 3840x2160, OoT3D, Inside the Deku Tree by a chest): bug report on a frame
that shows when closing the inventory (`<user>/bug-reports/20261203-121411-this-happens-when-closing-inventory`).

Observed: the frame shows the ITEMS label over the scene, a pale band at each side, the scene's
left part dark and its right lit. The closing twin of docs/issues/pause-open-frame.md.

## Cause and fix

The same as docs/issues/pause-open-frame.md: the `Camera2D_SetMatrices` override squeezed, in
place and again on every call, the top screen's own projections, which the game passes to the same
2D camera. The frames between B and the screen's state reaching 0 are the game's top screen (the
scene dimmed, ITEMS over it), drawn through those squeezed matrices: the dim in a band, the scene's
view narrowed, the pale sky past the walls at the sides. The override now widens only the touch
screen's own projection, into a copy. Reproduced in Link's house with interpolation on and off, and
gone after the fix (`scratch/lanes/pauseframe/before-*-close.png`, `after-*-close.png`).
