---
id: 0200
title: The game runs out of memory in the joined town
status: resolved
symptom: the game stops (PANIC) on the phone after the Song of Double Time, or on the PC after some crossings of Clock Town; the core's log ends with "Emulated program broke execution! Reason: PANIC"
tags: mm3d,area-changes,crash
created: 2027-01-02
updated: 2027-01-02
---

# The game runs out of memory in the joined town

Seen on the phone on 2027-01-01 (v0.21.0), after the Song of Double Time, with
`walk_through_town`. The phone's copy of the game's memory has the failed request:
`/actors/zelda2_link_new.gar.lzs`, 4,682,996 bytes, from `gGameHeap`. 14.5 MB of the 26.9 MB were
free, the largest piece 4,315,456 bytes.

Not a leak: three rounds of crossings with a reload of the scene after each leave the same
21.7 MB in use (5,081 blocks) every time. The joined town holds 3.4 MB more than the town alone,
and what is left is in pieces too small for Link's animations once the crossings have mixed it.
The same rounds stopped the game on the PC in the second.

## Fix

The game's heap is what its title's memory leaves beside the code and the graphics
(0x104370: the application's memory less 0x1F12000 and 0x20000), so the install gives MM3D the
console's 96 MB mode in its exheader (`GameName::memoryMode`, app/setup/install/game_set.hpp). The
heap is then 60.4 MB. The same rounds end with 28.6 MB free in one piece of 28.4 MB.
OoT3D keeps its 64 MB.

