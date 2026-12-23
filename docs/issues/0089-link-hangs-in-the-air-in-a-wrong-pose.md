---
id: 0089
title: "Link hangs in the air in a wrong pose"
status: resolved
symptom: "Link sits in mid air with two sticks in his hands"
tags: oot3d,crash
created: 2026-12-18
updated: 2026-12-23
---

# Link hangs in the air in a wrong pose

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-213837`.

In a grassy corner between a wooden and a stone wall Link hangs in the air, legs bent, and the core's log fills with unmapped reads of 0x3B4 at PC 0x466F98.

Traced from the log (the report has no state): at 1105.5 s an allocation at 0x454790, a material's
command buffer, returned null, and the game, which does not check, wrote the buffer from address 0.
Everything after, the reads of 0x3B4 and Link's pose with them, follows that.

The heap is the game's 5 MB for models, materials and lights (decomp/oot3d docs/notes/arena.md). It
does not leak: in the session's states its use rises and falls with the scene. It runs near full:
Hyrule Castle's grounds, minutes before, left 242 KB. How much of it our lawn, ivy and models take
is not measured.

Fix: the heap is 6 MB (patch/oot3d/hooks.s `model_heap_*`); the system arena it comes from had 3.8 MB
or more free in one block in each of those states. Built; to be seen in the game, with a room change
in the heaviest scenes, which take their rooms from the same arena.

Checked 2026-12-22 (harness on the Ally, the 6 MB heap): 3.5 to 4.1 MB is free in Hyrule Field, the
castle's grounds, Kakariko, Kokiri Forest and the Deku Tree, the same after 15 scene changes. In the
castle's grounds, opening the pause screens a few times took the free space from 3837 to 1682 KB,
and it stayed there through 11 more openings and after they closed; one visit through every tab
in another run took nothing. That is about what the report's session was short of.

Cause of that, found 2026-12-23: the single-screen menus' own layouts, made the first time a pause screen opens and
kept until the next play. Each of their 976 quads was made with a counter of digits it never shows, about 2 KB
apiece (`HudItemButtons_Init`, decomp/oot3d docs/pause.md). A visit "through every tab" that took nothing came
after they were made.

Fix: a layout has counters only where they show, the slots' column (`MenuLayout::Counts`,
`patch/oot3d/menu_layout.hpp`). Measured on the Ally in the castle's grounds: 3933 KB free before the first pause,
3941 with it open, 3936 after a visit through the tabs and 3963 after the next scene change. The tabs, the counts
in the grid and on the slots look as before (`inputtest menus-keys`, `slots`).

The report's own place was not played again.
