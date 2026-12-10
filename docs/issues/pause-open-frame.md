---
id: 0015
title: A broken frame as the pause screen opens
status: resolved
symptom: a pause screen frame shows the scene in vertical bands (lit, dimmed, lit), its name small at the top, no tabs or slots
state_items: S001
tags: oot3d,pause,top-screen
created: 2026-11-27
updated: 2026-12-08
---

# A broken frame as the pause screen opens

User, 2026-11-27 (Fedora, 3840x2160, OoT3D, Link's house): a bug report asking what this frame is
(`<user>/bug-reports/20261127-124427-geez-what-is-this-frame`).

Opening the pause screen shows the tabs at the left over the game's scene, the left half of the
screen black, the scene dark in the middle and lit at the right, the ITEMS label and a piece of the
slot column at the right edge.

User, 2026-12-08 (Mac through Painted Wall streaming, OoT3D, Link's house), still seen: a frame in
three vertical bands, the left lit, a darker middle band, the right lit, the ITEMS label at the
top and no tabs or item slots. The same frame as docs/issues/oot3d-inventory-close-frame.md.

## Cause

`touchProjection` (`patch/oot3d/top_touch_screen.cpp`, the `Camera2D_SetMatrices` override since
7f87eae) widened every projection handed to `gTouchCamera2D` while a pause screen or file select
was up, in place: clip y's scale times 0.8 and its offset moved. That camera is the renderer's one
2D camera, not the touch screen's alone: the top screen's draws set it too, through 0x2FC258 and
0x2FC300, with the top screen's 2D projection and its 3D perspective, matrices the game keeps from
frame to frame and passes several times a frame. Each pass squeezed them again, so the top screen's
dim and name were drawn into x 94 to 258 of 400 (0.8 to the fourth: 94.5 to 258.3, measured 94.3
to 258.3) and its scene through a narrowed perspective (the view swung wider, the void past the
walls purple at the sides). While a screen is up The One Screen swaps the screens and the top
screen's pass is not seen; the frames between B and the screen's state reaching 0 (`closing` ends
the swap while the item screen's state is 14, five ticks) show it. Not the replay: the same
frames with interpolation off, and none with our patch taken out while the screen was up. Found
by a ring of every call's camera, matrix, caller and clip y scale (decomp docs/file_select.md,
docs/pause.md).

The 2026-11-27 frame (tabs, black left half) is the same squeeze on an older build of the screens'
layout; the core refuses its state now (made by another core revision), so it was not replayed.

## Fix

`touchProjection` widens only the touch screen's own projection, the one whose clip y is
1 - x / 160 (x 0 to 320 across: the four layers' and TouchScreen2D_Begin's), and into a copy it
hands the game; every other matrix passes through untouched, so nothing compounds.

## Proof

Harness on the Ally, Link's house, D-pad Up opens the item screen and B closes it, every present
recorded (`scratch/lanes/pauseframe/`): `before-interp-on-close.png` and
`before-interp-off-close.png` show the banded frames (presents 4 to 13), `before-patch-off-close.png`
the game's own close; `after-interp-on-open.png`, `after-interp-off-open.png`,
`after-interp-on-close.png`, `after-interp-off-close.png` (and the .mp4s) every present whole: the
open dims the whole scene then shows the screen, the close shows the whole scene dimmed under the
screen's name, as the game draws it, then play. The Start prompt and the Gear screen open and close
whole too (`after-interp-on-prompt*.png`, `after-interp-on-gear*.png`).
