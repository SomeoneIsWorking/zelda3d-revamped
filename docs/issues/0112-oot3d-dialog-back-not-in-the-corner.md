---
id: 0112
title: "OoT3D: a dialog's BACK stands away from the corner"
status: investigating
symptom: "BACK drawn as a cut-off corner button 40 pixels in from the left, over Save completed"
state_items: S018
tags: oot3d,file-select,menus
created: 2026-12-24
updated: 2026-12-25
---

# OoT3D: a dialog's BACK stands away from the corner

Reported 2026-12-24 from the phone, on "Save completed." after a new file was named.

Cause: the button is drawn for the corner of the touch screen, which lies in the middle 320 of the top
screen's 400. File select's own BACK is moved 40 to the left (`initFileChooseQuads`), but what is said over a
screen is another object with quads and a BACK of its own (`Dialog_InitQuads`, decomp docs/file_select.md).

Fix: `initDialogQuads` (patch/oot3d/top_touch_screen.cpp) moves that one too, while the picture is widened. Not
seen in the game yet.

A finger did not press BACK but in its right third, in every menu that corners it: the game tests a box that
begins 4 pixels in from the touch screen's edge, and a touch left of that screen was handed over as 0.
`screenTouch` (app/src/game_screens.cpp) now keeps a touch 6 pixels inside the edges. Input test `touch` presses
BACK at the corners of its picture.

## The thin lines in the panels

The dialog's box shows a thin light line where its slices meet, and so do file select's panels (reported again 2026-12-25 from the
Mac, about 2000x1200). As in issue 0060: a panel is an end, a one-texel middle stretched and the end again, and the ends' cells
are read up to their edge, where filtering takes in the art beside them. The navy box's ends also hold a darker texel past the one
the middle repeats, so half a texel off left a dark line there (seen without a texture pack only). The buttons' words picked up
a line at their outer edge the same way, beside Start and across Copy. `trimCells` (patch/oot3d/menu_quads.cpp) ends each
piece at the nearest texel its neighbour is drawn from and takes half a texel off the words all round, in both screens' quads.

Seen 2026-12-25 without a texture pack at 1200x720: no line in the navy box, the files' panels, or by Start, Copy and Erase, at doubled
brightness too. A dialog over a screen, and its BACK, have not been looked at since.
