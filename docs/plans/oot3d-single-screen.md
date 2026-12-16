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

- User, 2026-12-15: the custom menus looked pixelated; more button prompts on both menu types
  and on the game's own menus; the tabs back from turned to along the bottom, the inventory
  smaller to fit, and prompts on the tabs.
  - Pixelation: the menu atlas (`tools/z3dmods/menu_atlas.py`) was drawn at 4 pixels a point
    without anti-aliasing (PIL's shapes have none), so at a 4K screen's 9x every edge was a
    stepped one enlarged 2.25 times. OoT3D's atlas is now drawn at 10 pixels a point (the app's
    highest render scale), each piece four times larger and reduced; to keep it 2560 pixels
    square its screen-sized frame is a backdrop and nine panel slices the patch stretches, and
    its button glyphs come from the prompt sheet instead. The game-screens inventory's panel and
    cells (`menu_art.py`) are supersampled too. MM3D's atlas is as before.
  - Prompts follow the device: every glyph is a cell of the message text's prompt sheet,
    which the pack draws as the pad's button or, while the keyboard is in use, the key
    (`MenuCanvas::icon`). Single screen: L and R beside the tabs, the footer's prompts laid out
    from the right (stick Select, A Move / Place / Equip / Play, B Close / Cancel), each slot's
    own button or key under its cell, and the "Slots 9-11: pad only" hint only on the keyboard.
    Game screens (`drawScreenPrompts`): the button that steps to each tab on its corner, the
    device's B over BACK's, and A's and the stick's words between BACK and the tabs.
  - Game screens: the tabs are along the bottom as the game lays them, 24 pixels right of
    BACK; the grid is the game's own 42 pixel items 48 apart, centred left of the slot column.
  - Seen on the Ally at 9x (`mpx-final`, `mpx-fr` in French): both layouts, pad and keyboard,
    and a click on the Map tab and on the map's Gear tab.
- User, 2026-12-15: in a build they tried, the menus seemed a still picture laid over the game that
  took no input, with the game's own menu heard underneath; they want the menus part of the game,
  coming and going with its own opening and closing, and a Save in them.
  - Input: the current build's tabs, cursor and L/R all respond (run ss3, with items given); the
    still picture was an older build.
  - Built in: with Single screen the pause screens are no longer swapped onto the top screen.
    The One Screen's `closing` is held while one is up and its `foregroundFrame` set for the top
    screen's pass (`top_touch_screen.cpp`), so the game's own top screen (the scene dimmed, the
    screen's name, the item's model) draws first and our menus over it, from the game's own
    screen draws. The menus fade in over the four ticks the game's state words read 13 and out
    over the four they read 14 (`menuPresence`), so they come and go with the game's own dim
    and its ITEMS / GEAR / MAP name; the book backdrop is left out. Runs ss4 (open), ss5
    (close).
  - Save: the footer's first prompt is START Save (a cell of the prompt sheet the game leaves
    empty, keyed to the app's Start key, Enter). START, or a click on it, saves through the game's
    own `Sram_WriteSave`, the routine autosave and the game's save prompt run, and the menus stay
    up; the prompt reads Saved for two seconds once the write is done. The One Screen makes START
    in the pause screens a B and a close; while our menus are up that B is taken back
    (`updateMenuSave`). Run sv1. Where the save puts Link on loading: `oot3d-resume-where-saved`.
- French and Spanish item names and descriptions ran past the panel: the game breaks them for its
  own box. The canvas now breaks a message at its spaces to the panel's width
  (`MenuCanvas::wrappedText`): names up to two lines about their middle, descriptions and the
  songs' words down to the slots' label, smaller only when that is not enough (run wfr3).
- The save prompt's BACK showed the game's B with the keyboard: `SaveMenu_Draw` is overridden to
  cover it with the device's B, as the other screens' BACK (run svk2: Backspace's key).
- The Map tab over the scene: the frame (backdrop and paper panel) is drawn under the game's map
  (`MenuCanvas::split` draws what the frame holds so far before the game's draw), the header and
  the Save prompt over it in the header right of R's glyph (the map reaches down to its own
  tabs; French's word made smaller to fit), its BACK is Close (Ally run allyfr, run mfr). The gear
  and map screens' state words read 10 while they close (the item screen's 14), so the frame
  fades with each screen's own closing (runs mst, gst, mapt3, mapt4). The game's map art is the
  game's own and goes when its screen ends.
- The menus are the game's, input and all (issues 0055 to 0062): they read the pad by name and a
  keyboard table of their own (Q and E tabs, Space, Backspace or Tab, Enter, X), and the cursor is
  the game's own column and row. A takes an item or a song and a slot button assigns it; B closes
  on every tab. Save steps through Saving... and Saved on a dark pill. The Map tab hides the
  game's tabs and BACK and draws the map scaled into the panel. With the keyboard the slots show
  1 to 8 in one row; the chord's four only with the pad (input test `menus-keys`, runs mn7, mn8).

## Left
- The Map tab's area-name box shows thin lines at its slices' joins, also with the texture pack off (issue 0060).
