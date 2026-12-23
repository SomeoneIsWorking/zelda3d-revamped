---
id: 0104
title: MM3D's dungeon rooms cover the region map's names on the Map page
status: resolved
symptom: "in Woodfall Temple the dark rooms of the floor map lie over half of the label Woodfall Temple"
state_items: []
tags: [mm3d, menus, map]
created: 2026-12-23
updated: 2026-12-23
---

# MM3D's dungeon rooms cover the region map's names on the Map page

Seen 2026-12-23 in the pictures of the new Map page, in Woodfall Temple. The rooms not yet visited are
dark and see-through, and lie over the region map: on 1F they dim half of the place's name, and zoomed
out they cover "Town and Field" and "Swamp". The dark rooms are also hard to tell from the dark map.

The game has these on two screens: the region map with its names on the top screen, the dungeon's floors
on the touch screen. They overlap only because our page puts both on one screen (plan 0094).

## Cause and fix

One page held both of the game's maps at once. In a dungeon the single-screen Map tab now shows one of
them, and X switches (`mapView`, `patch/mm3d/map_screen.cpp`): zoomed in, the floors alone on the panel's
paper, larger, with the dungeon's items and the floors' slider; zoomed out, Termina alone. Outside
dungeons the page is as it was.

The paper goes last in layout queue 1. `Graph_DrawTopScreen` draws all of Termina's map before that and
the quad queue the rooms are in after it. Tried first and wrong: the paper with the page in layout queue 3
covers the rooms too, and the rooms moved to quad queue 5, over the paper in layout queue 2, did not show.

The Map tab also no longer shows the lower edge of the game's own title bar, a dark strip under the
header in every view.

Checked in Woodfall Temple's three floors, zoomed out there, and in South Clock Town.
