---
id: 0060
title: The Map tab's art has seams and spills past the menu's frame
status: open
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

Still open: thin light lines across the game's area-name box (Kokiri Forest), at its slices' joins. They show with the texture pack off as well, so they come from the game's own quads at the upscaled resolution (run mn9).

User, 2026-12-23: the line in the area-name box is still there, and the map leaves empty paper either side of it; it should fill the panel.

The line: the box is quads 12 to 14 of `gMapMenuQuadPositions`, two 8 wide ends and a one-texel middle stretched between them. The likely cause is that upscaled, an end is sampled up to its cell's very edge, so filtering takes in the texel beside it. To try: the ends' cells half a texel narrower at the joins.

The sides: the map is quad 0, a 320x240 cell of `menu_map_parts01.ctxb` whose lowest 40 rows are blank paper. Tried on the picture itself, the game's and the texture pack's: its outermost columns stretched or mirrored over the sides repeat mountains and the compass. What looks right is the map at about the touch screen's own size, its blank foot cut off, its left and right edges fading over about 12 pixels into plain parchment from the sheet's lower right. The clouds, the marks, the box and the stylus's hit tests have to follow the new size and place.

2026-12-23, on the Ally: with the ends' cells half a texel narrower the line is gone (picture run oo-map; not landed yet). The sides of plain parchment were built and shown to the user, who did not like them and asked for a local image model to continue the picture past its edges. Moving quad 0 off the screen does not hide the game's own picture.

Since: v0.8.3.
