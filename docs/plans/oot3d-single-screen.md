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

## Left
- The mouse (MM3D's menu_pointer.cpp): clicking tabs, cells and prompts.
- A on the Songs tab playing the song.
- Each item's ammo and capacity as words (the icons' counts show the ammo).
- The item screen's held item while moving one, and its equip flight on the Gear tab.
