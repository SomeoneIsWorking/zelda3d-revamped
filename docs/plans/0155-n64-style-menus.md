---
id: 0155
title: "The N64 games' pause menus as an option"
status: in-progress
created: 2026-12-30
---

# The N64 games' pause menus as an option

Asked for 2026-12-30: the pause menu of the N64 games as a choice, with no N64 ROM needed from the player. The user's own N64
dumps on the development PC are the reference to match; the pictures are drawn as SVGs or taken from the 3DS games' textures.

## Design
- The N64 games' form: four pages as the walls of a room that turns from one to the next (items, map, quest status,
  equipment in Ocarina; items, map, quest status, masks in Majora), over the stopped game.
- It is to look like the N64 menus, side by side with pictures of them running: page layout, colours, frames, cursor, titles,
  the turn's speed and its sounds where the 3DS game has them. Nothing taken out of an N64 dump goes into git or a package:
  frames and page backgrounds are our own SVGs, icons and models the 3DS games' own from the player's dump.
- The numbers come from the N64 decompilations (zeldaret/oot `src/overlays/misc/ovl_kaleido_scope`, zeldaret/mm
  `src/overlays/kaleido_scope/ovl_kaleido_scope`): the
  pages' corners and places in the room, the camera's way round, the frames a turn takes, the cursor's moves and colours.
  The pictures of the games running are the check. The decomps' extracted art is the N64 games' and is not used.
  Neither repository carries a licence file (looked 2026-12-30), so their code is read for how the menu behaves and not copied.
- What the 3DS games added (more item slots, the notebook, songs played from the list) needs a place on the four pages.
- It is a second look over the same pages and the same input, drawn by the patch's menu canvas, not a second menu.
- Order: after issue 0135, plan 0137 and their release. First pictures of the N64 menus as the reference, then one page turning into the next in the game, before the others are drawn.

## The reference (2026-12-31)
Ocarina's N64 menu runs hidden here (mupen64plus unpacked into `scratch/n64`, a made save with every item, `shots.py oot`): the four
pages and the turns between them are pictured in `scratch/n64/shots/oot`. Majora's are in `scratch/n64/shots/mm`
(`makesave_mm.py`, a made flash save with every item and mask).

Read in zeldaret/oot `z_kaleido_scope.c`, and as the pictures show it:
- A page is a wall 240 by 160, scaled by 0.78, its middle 93.55 from the room's: items at -z, map at +x, quest status at +z, equipment
  at -x, each facing the middle. The eye is 64 from the middle on the far side and looks at it, 60 degrees high: a page takes 69% of the
  height, and the edges of its two neighbours show.
- A turn moves the eye in 16 equal steps along the straight line to the next page's place, looking at the middle all the while.
- Opening and closing, all four pages tip by 1.6 radians about their lower edge while the pictures' opacity rises.
- Items blue, map red, quest status olive, equipment green, each darker at its sides, over the game's darkened picture. The panel with the
  item's name, and the Z and R tabs at the sides, stand still before the room; the tabs draw back during a turn.

As Majora's pictures show it: the same room, turned the same way: items, map, quest status, masks. All four walls are one olive
stone with a raised rim, darker titles cut into it ("SELECT ITEM", "MAP", "QUEST STATUS", "MASKS"). Items and masks are six by four over the
dimmed scene; what a button holds has a white frame. The map fills its page. Quest status: the notebook at the top left, the heart beside it, the
four remains in a cross at the right, two rows of five songs with the staff under them, the sword, the shield, the quiver and the bomb bag at
the bottom right, small print of the maker's all over the stone. The cursor is four white rings that circle, not corners. The plate
names the page a pointer leads to ("To Map") in gold. The scene behind is hardly dimmed outside the page.

## How it can be drawn
The single-screen menus' layouts are drawn in the touch screen's layers under a projection the patch sets
(`patch/oot3d/one_screen.cpp`), and each layout's model has a world matrix of its own (`kModelSetMatrix`, a MTX34). All that lies flat is at
depth 0, so one projection whose divisor is 1 + k * depth leaves it as it is, and a page's layouts turned by their matrix stand as
its wall. `MenuCanvas` then draws a page as today and gives the page's matrix to the layouts it used (`split` parts one page's from
the next's), so a turn draws two or three pages.
Tried 2026-12-31: with the matrix's
row for across added to its row for depth, today's Items, Gear and Quest pages stood as one tilted wall in true perspective, text and icons too.
So the first step is today's pages on the walls of a room that turns; the N64 frames, colours and places follow page
by page.

## Ocarina's room (built 2026-12-31)
The option `menu_room` ("Pause menu style": Tabs or Nintendo 64) is in `patch/oot3d/options.toml`, Tabs until chosen. With
it the item, gear and map screens stay the hosts, and one room of four pages stands over them:

- `menu_room.cpp`: the room's measures, the turn, the four walls' matrices and the projection. Everything the menus draw goes through
  `MenuBackdrop_Draw`, so the game's own map screen stands on its wall too.
- `room_menu.cpp`: the pages, all in our own drawings (`tools/z3dmods/room_art.py`): the stone frames, the cursor, the counts, the hexagon
  of medallions, the heart, the notes and the staff; the items are the game's icons. The name's plate and the two pointers stand before it.
- The slots stand in one row over the page: an item, or a song on Quest, goes to a slot as with the tabs.
- A dungeon's map stands whole in an opening of its own width, five floors' buttons reaching its foot, with dark above and below its paper
  (`drawRoomMapBack`); the scene showed there and at both sides at first (seen by the user 2026-12-31).
- Extra items of the 3DS game (the boots, the ocarina in its own slot) keep the item screen's grid of five by four rather than the N64's six.
- The game's own badge, spinning item, description and most of its dimming are left out while the room is up.
- A touch or click on the page that faces is taken by a scale and a shift (`MenuRoom::onPage`); none is taken during a turn.
- The room takes 8 ticks to rise, to be seen rising, and 4 to go.

Seen in the Deku Tree, with a full inventory and on the overworld's map: all four pages, turns both ways, opening and closing.
Seen too: the keyboard, a pad (eleven slots in the row) and mouse clicks on items, songs, slots, pointers and Close; 21:9, 4:3 and an
upright window. The tabs, the 3DS game's own menus, touch and the ocarina's pages look as before. Not tried: a touch screen in the room.

## Majora's room (built 2026-12-31)
The same option in `patch/mm3d/options.toml`. The room itself (`patch/common/menu_room.hpp`) and its parts
(`patch/common/room_parts.hpp`: stone, rim, openings, plate, pointers, staff, cursor, counts, heart) are now both games'. Majora's own:

- `menu_room.cpp`: her layouts are drawn one by one through one view and one projection (decomp docs/ui.md "The layouts' camera"), which
  the patch sets anew at each layout that starts another wall.
- `room_menu.cpp`: the pages, all four one olive stone. Items is the 3DS game's five by four, Masks six by four, in dark openings. Quest
  Status has the notebook, which A opens and B closes with the menu (issue 0190), the heart, the instruments, the kept items, twelve songs over the staff,
  the remains in their cross, and the sword, shield and bags. The cursor is four circling rings, and what a slot holds has a white frame.
- The map is the game's own, models and labels, drawn whole into the page's opening by a smaller viewport between the layouts' queues
  (`insetTopMap`). It is there only while its page faces. In a temple the floors lie on paper. The game leaves the scene out while it
  shows a map, so the room then stands in the dark (`surroundMap`). Where there is none, as in the Lost Woods of the opening, the scene
  stays behind the room and only the game's shade is in the opening. The first v0.19.0 draft shrank the scene there too, which left flat
  blue around the pages (seen on the Mac, 2026-12-31).
- Items and Masks have play itself behind them as the Gear screen has, not the game's still picture, which would hold the room, nor its
  large model of the item.
- The game draws nothing while it changes screens, so a turn is drawn whole by the old screen, which then gives way.
- Quest Status' gear comes from the save: the game's Gear screen has its icons only once it has been up. The tabs' Gear page takes it too.
- Left out: the maker's small print on the stone, the plate's "To Map" on a pointer, and the N64's place for the slots.

Seen in South Clock Town and Woodfall Temple, with everything and with next to nothing owned: all pages, turns both ways, opening and
closing, keyboard and pad, clicks on pointers, items, slots and cells, an item, a mask and a song put on slots, a song played from the page,
the map near and whole, a temple's floors. Not tried: a touch screen in the room. A dungeon map's opening is dark on the pages beside
the one that faces, as the others' are.

The option is shown in both games' Display options, Tabs by default. The user likes the look (2026-12-31). To do: a touch screen. What else the N64
games' UI has is plan 0170.
