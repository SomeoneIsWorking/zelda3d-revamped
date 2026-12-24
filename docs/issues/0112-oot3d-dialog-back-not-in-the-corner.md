---
id: 0112
title: "OoT3D: a dialog's BACK stands away from the corner"
status: investigating
symptom: "BACK drawn as a cut-off corner button 40 pixels in from the left, over Save completed"
state_items: S018
tags: oot3d,file-select,menus
created: 2026-12-24
updated: 2026-12-24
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

The dialog's box also shows two thin lines where its slices meet; not looked into yet.
