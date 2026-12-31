---
id: 0157
title: The button caps cover the lower part of the items in the BUTTONS row
status: resolved
symptom: on the Items page the caps in the BUTTONS row lie over the lower part of the items
state_items: S012
tags: [hud, menu, oot3d, mm3d]
created: 2026-12-26
updated: 2026-12-31
---

# The button caps cover the lower part of the items in the BUTTONS row

Seen 2026-12-26 on Fedora in OoT3D and 2026-12-30 on macOS in both games, texture pack on or off.

## Cause and fix (2026-12-31)
A slot's cell held the item down to 14.5 points and its cap from 13 on, so the two shared 1.5 points. The cap is 2 points
lower now and the item half a point higher (`tools/z3dmods/menu_atlas.py` `GLYPH_Y`, `kSlotItemY`), and the rows are 29
points apart; the Songs and Ocarina's Items panels start their slots 2 points higher to keep two rows above the footer.
Seen in both games with the pad's eleven slots and the keyboard's eight (`menus-keys`, `menus-mm3d`).
