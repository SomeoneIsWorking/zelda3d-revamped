---
id: 0093
title: "Item counts sit on black boxes, and MM3D's Items and Masks tabs are cut off"
status: resolved
symptom: "a black box behind the counts on the HUD and in the inventory; tabs without a bottom edge"
state_items: S001,S015
tags: oot3d,mm3d,hud,menus
created: 2026-12-22
updated: 2026-12-22
---

# Item counts sit on black boxes, and MM3D's Items and Masks tabs are cut off

Reported 2026-12-22 on frames of both games with the game's own pause screens: the counts in play
have a dark box behind them, those in the inventory are blocky and boxed too, and MM3D's two tabs
left of the grid look unfinished.

## Cause and fix
- In play the app drew each count on a solid plate, to hide the ring's rim. It now has the outline
  the other counters have (`app/src/hud.cpp`; the plate inks are gone).
- In the inventory the digits are the games' `num_all00`, whose cells are filled with black. Both
  sheets are drawn again in the HUD's type (`sets/hud/*.json`, the "row" edit).
- MM3D's tabs are made to stand on the screen's bottom edge, and stood free beside the grid. Their
  bottoms, and their shadow's, are closed with their own top edges (the "flip" copy).

Seen in OoT3D (input test `slots`, 2026-12-22): no box in play or in the inventory; the
inventory's digits are set wide apart. MM3D's are checked as images only. The game's own pause
screens leave the product with plan 0094, which ends both leftovers.
