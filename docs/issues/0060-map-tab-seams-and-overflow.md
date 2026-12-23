---
id: 0060
title: The Map tab's art has seams and spills past the menu's frame
status: resolved
symptom: seams in the area label, the game's own tabs and BACK; the map covers the header and footer
tags: oot3d,menus,map
created: 2026-12-16
updated: 2026-12-23
---

# The Map tab's art has seams and spills past the menu's frame

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report of seams in the Kokiri Forest label, the game's tabs and BACK, and that the map does not fit the menu's section (`<user>/bug-reports/20261216-183445`).

The map screen is the game's own, drawn at its own place and size over the frame: it covers the header's rule and the footer, and its own tabs and BACK duplicate the header's tabs and B.

Partly fixed: the game's own tabs and BACK are moved off the screen while the single-screen Map tab is up (patch/oot3d/pause_quads.cpp `build(hidden)`). The map is drawn scaled into the panel between the header's rule and the frame's foot: the touch screen's projection is scaled while the tab is up (patch/oot3d/top_touch_screen.cpp `touchProjection`). The menus' frame is placed back by as much (`MenuCanvas::undoScale`), its sides are drawn again over the clouds that reach past the map, and the stylus's hit tests undo the scale (patch/oot3d/pause_screens.cpp). Run mn7: the map sits inside the frame.

Fixed 2026-12-22 (plan 0094): the redrawn sides covered the frame's gold top and bottom edges and the header's rule beside the map with plain paper; they are now drawn with the frame's own slices.

## The line in the area-name box
The box is quads 12 to 14 of `gMapMenuQuadPositions`, two 8 wide ends and a one-texel middle stretched
between them. Upscaled, an end was sampled up to its cell's very edge, so filtering took in the texel
beside it, a thin light line at each join, with the texture pack off as well. The ends' cells are now half a
texel narrower at the joins (`patch/oot3d/pause_screens.cpp`), in both menu designs.

## The empty paper beside the map
User, 2026-12-23: the map should fill the panel; by cropping it a little, not stretching it.

The overworld's picture is quad 0, a 320x240 cell of `menu_map_parts01.ctxb` whose lowest 40 rows are blank
paper. The part from column 1 to 317 and row 13 to 178.5 has the panel's proportions and holds every
place that can be picked. The patch draws that part itself (`patch/oot3d/map_sheet.cpp`), the game's own quad
showing a clear texel, and the touch screen's projection scales everything over it evenly by the same amount
(`mapTabScale`), as the stylus's hit tests do. The frame's top and sides are drawn again over the clouds
that reach past the part shown. The name box is put at the panel's lower right, each frame, since the
game sets those quads' columns and widths again as the map opens. A dungeon's map is as before.

Tried and dropped: the picture's outermost columns stretched or mirrored over the sides (mountains and the
compass repeat); the map at its size on plain parchment (built; the user did not like it); an image model
continuing the picture past its edges (not needed once cropped).

Known: Lake Hylia lies near the picture's foot, so the cursor on it reaches a little over the panel's edge.

Seen 2026-12-23 on the Ally: the map fills the panel with its own proportions, the name box has no line; the
D-pad and clicks reach the places at the map's left, right and lower edges; the input tests menus-keys, gaps,
slots and pause-wide (the game's own design, unchanged but for the line) pass. Death Mountain, the highest
place, was not marked in the test file even with the whole map shown, so its cursor was not seen.

Since: v0.8.3.
