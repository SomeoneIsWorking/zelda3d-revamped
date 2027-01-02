---
id: 0207
title: The phone stalls as a block of graphics memory is given back and asked for every tick
status: open
symptom: Majora's Mask 3D on the phone drops to about 20 updates a second in a part of Clock Town and is fast again after the next area
state_items: S012
tags: [performance, android, renderer]
created: 2027-01-02
updated: 2027-01-02
---

# The phone stalls as a block of graphics memory is given back and asked for every tick

Reported 2027-01-02 by the user ("the game has slowed again"), build `5bfcd83`, HD textures on. The session's log: full speed to
12:38:50, then 19 to 21 updates a second for two and a half minutes, then full speed again after a change of area. About eight frames a second took 60 to 110 ms.

## Found

A recording of the slow time (simpleperf, 8 s) has 82 gaps over 15 ms in the game's thread, 3.3 s in all, most about 60 ms, on the fastest core and with the time counted as the
thread's own: one long call into the system each. One of normal speed (2027-01-02 02:08) has one gap. The calls beside the gaps are
`RunGarbageCollector` > `vkFreeMemory` and `CreateSurface` > `vkAllocateMemory`, and the normal recording has neither.

The game makes some surfaces anew each tick. The allocator (VMA) has memory in blocks of up to 256 MB. Once the blocks in use are full to the brim, the new surface gets a block
of its own; that is empty when the surface goes, and the next free in another block gives the empty one back to the system. The next tick asks for it again.
Whether it happens depends on how full the blocks are, so on the area and the texture pack.

The slow recording of 2027-01-02 02:05 is another kind: its gaps, 17 ms each, stand beside `DownloadSurface`, without any memory call. Not explained.

## Fix

The core keeps a dropped surface's images for the next of their kind (azahar `84654b08b`, `ImageStore`): 120 frames and 96 MB at most.

Not seen yet on the phone in the place where it was slow.

## Not a fault

The same report had a picture of the board by North Clock Town's gate that ends past the gate's post. The original's does too: the same with the joined town on and off (PC).
