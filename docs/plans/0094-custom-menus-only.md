---
id: 0094
title: "The custom pause menus are the only ones offered"
status: done
created: 2026-12-22
---

# The custom pause menus are the only ones

Decided 2026-12-22: the player only wants our single-screen menus, so the games' own pause screens
are no longer offered in either game. Their code stays and keeps working: other players may ask
for them back.

## Design
- What "Single screen" shows is what everyone gets. The "Pause menus" option stays defined but
  marked as not offered: the options screen does not list it, and a value an older version stored
  is ignored. Taking the mark away brings the choice back.
- Before that, each thing they could do is found in ours, in both games, by pad, by
  keyboard and by mouse: assigning to every slot (the chord's too), equipping, songs, the map's
  floors and areas, saving, and what only a story moment opens (choosing where to soar, giving an
  item to someone, the ocarina's list).
- The look is checked on every tab against the plate, count and edge faults of 0093.

## Done when
Both games' pause screens are ours in the running product, the input tests cover them, and one short
test a game still runs the old ones.

## State
- The mark is `hidden = true` on `menu_layout` in both games' `options.toml` (docs/app.md
  "Options"); taking that line out offers the choice again. `--option menu_layout=0` runs the old
  screens, as the input tests `pause-wide` (OoT3D) and `menus-old-mm3d` do.
- Found missing in MM3D's menus and added: the Gear tab with the Pictograph Box's picture, the
  item, mask or pictograph a talk asks for, the Song of Double Time's hour, the keyboard's slots
  and prompts, and B closing every tab (docs/plans/single-screen-menu-mockups.md, 2026-12-22).
- Seen on the Ally 2026-12-22 and 23, 3x and 6x: every tab of both games by pad, MM3D's Items and Songs by keyboard,
  a taken item, the empty Notebook and Schedule, a talk's item, mask and pictograph choices, the Song of Double
  Time's hour, French and Spanish tabs.
- Faults those runs showed, put right: Masks entered from Gear stopped the tabs (the still background was never
  made); a held LT or RT stepped more than one tab; the Map tab of OoT3D lost its frame; the keyboard's eighth slot
  was cut on Songs; the magic arrows showed no count; a long Spanish song name ran into its notes.
- Then: the Song of Soaring's map kept the tabs, had Confirm beside the edge and its instructions over the map
  and the question; the pictograph kept the game's title bar; M opened the map and no longer closed it.
- Player feedback 2026-12-23: the button in the corner of MM3D's Map page (A with a plus) did not say what it
  does; it should explain itself or go. It went. On the 3DS it enlarges the touch screen's small map at the
  magnifier and lets a drag move that view (decomp docs/ui.md "Map screen"); on one screen that map is fitted to
  one size, so A, the magnifier and the arrows showed nothing more. Only South Clock Town and Woodfall Temple
  were tried; no other town, field or dungeon was. The page's own Return, A and X corner pieces are now our
  footer: the place's name at the left, X with "Zoom in" or "Zoom out", and B to close, each a click too;
  choosing where to soar has A "Choose" and B. The game's own menus keep its pieces.
- The same look showed a dungeon's Map page unfinished: its items lay over Return, the floors' slider over the
  middle and its map small in the corner. The items now end above the footer, the slider is at the right edge
  and the floor's map stands large beside it.
- Run on the Ally 2026-12-23, shots looked at: `menus-mm3d`, `menus-old-mm3d`, `menus-keys`, `map-first-mm3d`,
  `map-zoom-mm3d`, `masks-mm3d`, `notebook-mm3d`, `verbs-mm3d`, `gaps`, `pause-wide`, `options`, `options-oot3d`,
  `slots` and `slots-mm3d`; every tab of both games at 6x with a pad and with keys.
  The Map page's change came after `menus-keys`, `gaps`, `pause-wide`, `options`, `options-oot3d`, `slots` and
  OoT3D's pictures, which were not run again; the MM3D ones were.
- A second look at both games side by side, 2026-12-23, put right: OoT3D's notes all stood on one line of the staff
  (now by pitch, as MM3D's); its song list has each song's notes; its pages began well in from the left, because the
  app's stylus stops at the touch screen's middle 320 columns: a click left of them now reads as the first cells, and
  the pages use the whole panel with MM3D's rule; MM3D's Map page and pictograph covered the frame at the sides and
  foot. Each game keeps its own font (docs/plans/single-screen-menu-mockups.md) and prompt pictures. Seen on the Ally
  at 6x: OoT3D's tabs with everything owned and all twelve songs, in English and French, and MM3D's world and
  Woodfall Temple maps; `menus-keys` (now every OoT3D tab by pad and clicks at the left edge), `menus-mm3d`, `map-zoom-mm3d`.
- Not seen: a filled Notebook in these runs, a real photo in the pictograph's view (the test's save has none), the
  Song of Soaring's map with a real keyboard (its prompts were seen as keys), the menus by touch (plan 0092).
- Left: the French map's words (0100), the thin lines in the area names' box (0060), and the tiny words on the
  Return and Space key caps, which the setup draws.
- Not drawn: the touch screen's `ReturnToStart` (`gUiScreens[15]`), which takes no input.
