---
id: 0172
title: The touch buttons are all over the place, and their pictures do not go together
status: resolved
symptom: on the phone the touch buttons follow no pattern; white marks stand beside painted item icons; stray dark pixels in two of them
state_items: [S018]
tags: [android, touch, hud]
created: 2026-12-31
updated: 2026-12-31
---

# The touch buttons are all over the place, and their pictures do not go together

Reported 2026-12-31 from a picture of Majora's Mask in play by touch; Ocarina had the same layout.

## The places
The right thumb's buttons hung from the minimap's top edge at hand-picked spots, the target and a row of four stood on the left, and the
slots filled two rows over all of it. Now:
- the right thumb's buttons fan out from the sword in the corner: action, target and shield on the first arc, the slots evenly on two more;
- the pouch, map, view and options are one row in the corner above;
- the left side holds the stick alone, and by touch the minimap stands there under the hearts and magic (`minimap.cpp`, both games).

## The pictures
The marks were white silhouettes (port-assets `touch-controls`) beside the games' painted items, sword and eye. The buttons show the games' own
pictures now: the pouch, the map's scroll, the shield Link carries, the eye. What the games have no picture of (target, options, confirm,
back, skip) is painted to go with them, port-assets `touch-painted`. With nothing for A to do its button is an empty ring.

## The dark pixels
- Majora's eye was cut from its sheet with the tops of the letters "View" under it.
- The hand on the action button carried a small plus drawn as a dark line alone. The hand is gone.

## Icons parked beside the screen
On a phone's wide picture a skull stood in Ocarina's play and a chest and a key beside its dungeon map: the game parks icons it does not show just past
the edge of its own screen. They are taken away where they are drawn (`menu_quads.cpp` hideParked), as file select's were. By touch the
game's own menus no longer show the shoulder buttons' marks on their tabs, which are tapped; the tabs stand in the middle under
the map there and in a wide window (`pause_quads.cpp`), where they stood right of it to leave room for prompts.

Checked by the touch tests of both games, in a 16:9 window and in the phone's shape, 2026-12-31.
