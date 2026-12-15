---
id: 0010
title: A line under the F key
status: resolved
created: 2026-11-27
updated: 2026-12-15
---

# A line under the F key

User, 2026-11-27 (Fedora, 3840x2160, OoT3D, Kokiri Forest): a bug report of a texture seam under the F
key (`<user>/bug-reports/20261127-124315`).

A thin dark vertical line runs down from the F key's left edge, the height of the View eye beside
it. It shows with the keyboard last (`device keyboard` on the report's state).

## Cause
`tools/z3dmods/hud_icons.py` `_png` cut a piece's cell from the texture pack's 8x copy of
`menu_top_parts00`. The pack's upscaled art spills a few pixels over the game's cell edges: the grey
bar left of the eye's cell reaches 6 pixels into it (alpha 89 down to 45), while the game's own
sheet is empty there. The cut `view.png` carried that spill as a column at its left edge, drawn
the eye's full height below the key cap. Most item icons carried a neighbour's spill along an edge
the same way.

## Fix
A cell cut from the pack keeps only the ink joined to the game's own art in that cell (`_Sheet.art`):
the pack's ink is grown by two pixels, flood-filled from each of the game's ink pixels, and the
rest is cleared. Removed pixels across both games' 443 pieces and icons are edge spills and
isolated specks; Navi's glow, the sword's tip and the card's outline past the game's box stay.
The report's state with the keyboard shows the eye without the line.

## Again in the item menus (2026-12-14)
User, 2026-12-14 (Fedora), a shot of the OoT3D menu: rogue pixels, a dark line along the bottom of
an item's cell. The game's own menus draw the icons straight from the pack's copy of the icon
sheet, which the fix above never touched: the pack's art of each row spills a 3-pixel band into the
cells of the row below (the hammer's cell, rows 333 to 335; the green crystal's). The install now
writes the pack's sheet with each icon cell cut the same way (`hud_icons.cleaned_sheet`, through
`_Sheet.art`) as a texture of the set. Checked on the written sheet: the bands are gone and the
icons' own ink is unchanged. Not yet seen in a menu with those items: the harness file holds none.
