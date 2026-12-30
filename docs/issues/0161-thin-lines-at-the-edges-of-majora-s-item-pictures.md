---
id: 0161
title: Thin lines at the edges of Majora's item pictures in the menu
status: resolved
symptom: on Majora's Items page thin dark lines stand beside or under the item pictures (left of the bow and the bottle, under the bomb)
state_items: S012
tags: [menu, mm3d, oot3d, texture]
created: 2026-12-30
updated: 2026-12-30
---

# Thin lines at the edges of Majora's item pictures in the menu

Seen 2026-12-30 on macOS, 2940 by 1846, the v0.16.0 package without a texture pack.

Two causes, both of drawing a sheet at another size than its own:

- A cell drawn to its very border takes in the next cell's first pixels as it is smoothed. Both games'
  item sheets did it; in Ocarina the line stood under the bomb. The menus now read each item's cell half
  a sheet pixel in from its edges (`patch/mm3d/menu_canvas.cpp`, `insideCell`; `patch/oot3d/menu_canvas.cpp`,
  `MenuCanvas::item`).
- The menus' own sheet held black in its clear pixels, which the smoothing mixed into every edge: a dark
  rim inside each cell's frame, (170, 161, 139) between a frame of (210, 195, 165) and a ground of
  (236, 224, 196). A clear pixel beside a drawn one now has that one's colour (`tools/z3dmods/menu_atlas.py`,
  `_clear_coloured`).

Checked 2026-12-30 without a texture pack at 1200 by 720, 2000 by 1200 and 2800 by 1680 in both games: no
line beside a picture, and no colour darker than the frame between a frame and its ground. Not seen on
macOS, where it was reported.
