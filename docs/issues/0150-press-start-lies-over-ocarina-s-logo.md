---
id: 0150
title: "PRESS START lies over Ocarina of Time 3D's title logo"
status: resolved
symptom: "on OoT3D's title the words PRESS START are drawn across the logo"
state_items: []
tags: oot3d,title,hud
created: 2026-12-29
updated: 2026-12-30
---

# PRESS START lies over Ocarina of Time 3D's title logo

Seen 2026-12-29 in v0.15.0's package and in the pictures of v0.14.0 and v0.14.1: the words, which the 3DS shows on its
lower screen, are drawn in the middle of the picture and so across the logo. They belong below it, clear of the
copyright lines.

Cause: the words are the one sprite (`ModeSelect.prompt`) of a page made for the lower screen, where they stand in the middle; the
patch lays that page over the title.

Fix: the patch's override of the page's sprites (`queueModeSelectSprite`, `patch/oot3d/one_screen.cpp`) draws that one 64 pixels
lower and at 0.7 of its size, about its middle: between the logo's last line and the copyright's, beside the sword's point. Seen
on the harness from the title's start to the logo at rest, with the texture pack.
