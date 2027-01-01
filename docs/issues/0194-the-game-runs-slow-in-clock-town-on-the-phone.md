---
id: 0194
title: The game runs slow in Clock Town on the phone
status: open
symptom: Majora's Mask 3D on the phone runs at 23 to 25 updates a second in Clock Town instead of 30
state_items: S012
tags: [performance, android, hud]
created: 2027-01-01
updated: 2027-01-01
---

# The game runs slow in Clock Town on the phone

Reported 2027-01-01 by the user ("there is also slowdown I think"), build `0788300`. Measured on the phone in South Clock Town: 23 to 25
updates a second, 16.6 at one place, the game's thread at 89% of a core, no thermal throttling.

## Found: the HUD was made after every slice of emulation

`Emulator::onFrame` calls its observers after every slice the core runs, of which a frame has several. The HUD and the achievements were made each
time, and only the last was shown. Each HUD also built a file path and a text for every picture it only looked up.
On the PC, South Clock Town standing, instructions of the app in 600 frames (`perf`, user code): 12.97 billion before, 8.24 billion after; the HUD was 41% of
the samples with a call stack and is not among the first forty entries any more. Both follow `Emulator::onFrameShown` now, once for each frame shown,
and the atlas is looked up without making text (`hud_atlas.hpp:Look`). The picture of one moment with the HUD is the same to the pixel.
What the HUD shows is read right after the frame before, so up to a 60th of a second earlier than it was.

The walk-through town itself costs 12% there (12.97 billion with it, 11.59 without, before the change).

## To do

- Measure on the phone: not run there since.
- Next by size on the PC: the core copies a draw's vertices each time it is drawn (`RasterizerVulkan::SetupVertexArray`, 22% of what is left).
