---
id: 0067
title: "File select fades only the middle of the screen"
status: resolved
symptom: "the fade over file select leaves a lighter band at each side"
tags: mm3d,file-select,fade
created: 2026-12-18
updated: 2026-12-22
---

# File select fades only the middle of the screen

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211057`.

"Start playing on this file?" fading out: the dim covers about 10% to 90% of the width, the sides and the ends of Return and Options stay lighter. OoT3D had the same kind of fault (fade-not-widened.md).

Root cause: the file list's layout has a black of its own, `black_screen`, the touch screen's 320
wide. In the report's state it lies from 40 to 360 at half strength over the top background's black,
which spans the screen; only the prompts' black had been widened.

Fix: `FileStartPage::build` (patch/mm3d/file_start_page.cpp) widens it to the top screen.

In the game, on the files page ("Save completed") the black still ended at x 360, since
the list was clipped there to hide the Start page's buttons waiting beside it. Those buttons now wait
under the screen (`FileStartPage::placeRow`) and the list is not clipped.

Seen in the game 2026-12-22 (harness on the Ally): "Save completed" lies on black from edge to edge, and
"Start playing on this file?" fades out evenly over the whole screen, its buttons with it.
