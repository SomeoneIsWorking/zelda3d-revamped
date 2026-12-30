---
id: 0159
title: Majora's menus stay shut after the language is changed in play
status: resolved
symptom: in Majora's Mask 3D, after an option that boots the game again in play, Start, the map and the gear buttons do nothing; walking and items work
state_items: S012
tags: [input, menu, mm3d, options]
created: 2026-12-30
updated: 2026-12-30
---

# Majora's menus stay shut after the language is changed in play

Found 2026-12-30 on macOS with the v0.16.0 package before it was published, three times of three: a
file in Clock Town, Options, System, Language to another one. The game goes on in the same place and
Start then opens nothing. Ocarina of Time 3D is not affected, and no released version has it for the
language. The Debug tab's load of a file from the title had it too.

## Cause

The game starts the service that reads ZL, ZR and the C-stick on its file select screen only
(decomp/mm3d docs/save.md, `ExtraPad_Start`). A file loaded from the title past that screen
(`loadFile`, patch/mm3d/debug_tools.cpp) never started it: the pad then has no ZL and ZR, and Select
comes as Start. The app gives Majora's menus as Select, and as ZR with a button.

## Fix

`loadFile` starts the service as file select does. `inputtest boot-options-mm3d` pressed for the menu
after the change but only took a picture, which showed the fault; it now fails unless the menu opens.

## Ruled out

The still background's state (`PauseBackground_IsReady`), the HUD's visibility, a text left up, a
pressed widget and the return point were the same after both ways in.
