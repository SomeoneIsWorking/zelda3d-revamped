---
id: 0101
title: "MM3D: opening the map first thing after loading closed or froze the game"
status: resolved
symptom: "a file is loaded, M or LB with View is pressed before anyone has spoken, and the game freezes or closes"
state_items: S001
tags: mm3d,menus,map,crash
created: 2026-12-23
updated: 2026-12-23
---

# MM3D: opening the map first thing after loading closed or froze the game

`inputtest verbs-mm3d` on the Ally, with the single-screen menus, five runs of five (2026-12-23): M in South Clock
Town froze the app, and three of them ended with the core stopped at PC 0, LR 0x196100. The harness's runs open Items
first, which hides it. On main `inputtest map-first-mm3d` stopped the core (status 14) as M was pressed.

## Cause

A menu's label is parsed into the message box's own set, so `restoreWindowMessage` (`patch/mm3d/menu_canvas.cpp`) sets
the box's message again. The box has a text state only from its first opening on; before that `MessageWindow_SetText`
lays the text out through whatever the heap held (decomp docs/message.md "Parsing"). Items' own screen opens the box
for its description; Map does not. The function came with 62195d6 (2026-12-04), so v0.8.2 to v0.9.0 have it too, but
only with "Pause menus" set to "Single screen", which was not their default.

## Fix

The box's message is set again only while the box is up (its state is not 0). A closed box prints nothing, and opening
it sets its message anyway.

## Proof

`inputtest map-first-mm3d` opens the map first, by key and by pad: with the fix the map opens and closes both ways,
two runs of two on the Ally. `slots-mm3d` there then passed whole; the run before it had ended after its first song
picture with nothing from the game in the log and its error not kept.
