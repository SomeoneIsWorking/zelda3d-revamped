---
id: oot3d-single-screen
title: "OoT3D's single-screen pause menus"
status: in-progress
created: 2026-12-08
---

# OoT3D's single-screen pause menus

The request: MM3D's single-screen design (docs/plans/single-screen-menu-mockups.md,
patch/mm3d/pause_menu.cpp) adapted to Ocarina of Time 3D, as the same patch option, "Pause
menus" (`menu_layout`, Display): "Game screens" (the default, the game's screens widened as
before) or "Single screen". Everything is drawn by the modded game in its own look; no app panel.

## Design
- The game's three pause screens keep running under the tabs, and their updates and draws are
  ours first (`patch/oot3d/hooks.s`): the item screen is the Items tab, the gear screen the Gear,
  Quest and Songs tabs, the map screen the Map tab. The screens' own L and R steps (decomp
  `docs/pause.md`, "Between the screens") are the steps between tabs; we take R and L inside the
  gear screen's three tabs and the two that would wrap from Items to the Map and back.
- Drawing (`patch/oot3d/menu_canvas.cpp`): pools of the game's own HudItemButtons layouts
  (`menu_layout.hpp`) in the touch screen's pass, which the One Screen shows on the top screen
  (the top screen's x less 40). Four kinds: the menu atlas shared with MM3D
  (`tools/z3dmods/menu_atlas.py`), the game's item icons with their counts, glyphs of the game's
  text font from a white copy of its static glyph texture (`tools/z3dmods/text.py` `menu_sheet`,
  the set's own redrawn font; advances from the font in memory, `font_atlas.hpp`), and the
  message text's prompt icons (`message/parts.ctxb`) inline. Text is the game's message file:
  our words (`patch/oot3d/menu_text.toml`) are added past its last message at install, in
  English, French and Spanish, and the items' names and descriptions are its own messages split
  in two.
- Items: the item screen's grid nodes (`SaveContext.itemMenuChild/Adult`) and its cursor, which
  the game's update still moves (item_grid.cpp), the cursor's item large with its name, count and
  description, and the eleven slots (number keys assign as on the game's screen).
- Gear: swords, shields and tunics, the four upgrades; our cursor, A equips through
  `GearMenu_Equip`; the worn ones dotted (`gGearMenuEquipped`).
- Quest: medallions, stones, the ocarina, Stone of Agony, Gerudo's Card, tokens with their count,
  heart pieces with theirs.
- Songs: the twelve songs (learned ones named, a dot each), the cursor's song's notes as prompt
  icons over a staff, what it does, and the slots (number keys assign the song).
- Map: the game's map, our header over its top.

## Done since landing (2026-12-08)
- The mouse: clicking a tab steps the game's own L/R to it; clicking a cell selects it, a second
  click presses A; clicking a prompt presses its button. Every clickable thing sits within top x
  40..360, the part of the screen the app maps onto the touch panel. A click acts as the stylus
  lifts: GearMenu_Update (0x424300) runs its cursor update, which holds the gear screen's B close
  (0x438720), only while the stylus is up.
- A song's slot shows the ocarina, as MM3D's does; the HUD's icons have none for songs.
- A on the Songs tab plays the song when one of the 11 slots holds it: the menus close and that
  slot is pressed once play is back, so the game takes the ocarina out on that slot's lane and
  plays the notes. Without such a slot there is no safe path: the song player needs the ocarina
  on a button the game reads, so the prompt is hidden. A song's slot new on its lane is pressed a
  frame after the lane has it (slot_items.cpp): pressed in the same frame, the ocarina did not
  come out, from the keys as from the menu (runs mouse2, mouse3; fixed in mouse4, mouse5).
- Ammo and capacity as words for sticks, nuts, bombs, arrows and seeds (the capacity from the
  game's upgrade tables), the count alone for bombchus and beans.
- The item being moved is drawn lifted over the cursor with its old cell empty; the Gear tab
  draws the equip flight from the cell to the big cell.
- The keys hint says the truth in both games: keys 1-8 are slots 1-8, slots 9-11 are pad only.

## Left
- Nothing from the first list.
