---
id: 0175
title: Majora's pause menu reads memory that is not there
status: open
symptom: "z3d_core.log fills with 'unmapped ReadBlock' errors as Majora's Mask 3D's pause menu opens; nothing looks wrong on screen"
state_items: []
tags: mm3d,menus
created: 2026-12-31
updated: 2026-12-31
---

# Majora's pause menu reads memory that is not there

Seen on the Mac with v0.20.0 and v0.19.0 alike: about 14,600 lines each time the menu opens, from the game's PC 0x00124EC0, at addresses
around 0xDEDEDFxx, which looks like memory filled with a pattern and never set. To find: which object the pattern stands in, and whether the
patch opens the menu with a part the game would have set up. Each line is written to the log, so it also costs time as the menu opens.
