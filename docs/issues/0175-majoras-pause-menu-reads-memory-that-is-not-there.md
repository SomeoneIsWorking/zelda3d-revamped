---
id: 0175
title: Majora's pause menu reads memory that is not there
status: investigating
symptom: "z3d_core.log fills with 'unmapped ReadBlock' errors as Majora's Mask 3D's pause menu opens; nothing looks wrong on screen"
state_items: []
tags: mm3d,menus
created: 2026-12-31
updated: 2026-12-31
---

# Majora's pause menu reads memory that is not there

Seen on the Mac with v0.20.0 and v0.19.0 alike: about 14,600 lines each time the menu opens, from the game's PC 0x00124EC0, at addresses
around 0xDEDEDFxx, which looks like memory filled with a pattern and never set. 

**Cause, from the code.** 0x00124EC0 is `Graph_FrameEnd`, where the app's frame interpolation reads what the game drew. The skeleton track goes by
the skeletons drawn in the tick; one that is freed again within it is filled with the pattern, so its limb count reads as 222 and its joint table as
an address with no memory. Each limb was a failed read and a line in the log. Nothing was drawn from them.

**Fix, not run yet.** A skeleton whose joint table is not in the game's memory is left out (`SectionReplay::Mapped`, core abf20a19f). To check:
Majora's pause menu opened, no such line in z3d_core.log.
