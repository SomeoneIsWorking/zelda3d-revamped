---
id: 0161
title: Thin lines at the edges of Majora's item pictures in the menu
status: open
symptom: on Majora's Items page thin dark lines stand beside or under the item pictures (left of the bow and the bottle, under the bomb)
state_items: S012
tags: [menu, mm3d, texture]
created: 2026-12-30
updated: 2026-12-30
---

# Thin lines at the edges of Majora's item pictures in the menu

Seen 2026-12-30 on macOS, 2940 by 1846, the v0.16.0 package without a texture pack.

Each line looks like the edge of the picture beside it on the game's icon sheet: drawn this large, the
smoothing at a cell's border would take in the first pixels of the next cell. Not proven yet. 0010 is
the same look from another cause, spill inside the texture pack's own sheet, which the setup cleans.
To check: whether Ocarina's menu without the pack has it, and whether drawing the cell half a pixel
in, or giving the sheet's cells a clear border at setup, removes it at every window size.
