---
id: 0158
title: "Ocarina's own keyboard asks for a file's name in both games"
status: done
created: 2026-12-30
---

# Ocarina's own keyboard asks for a file's name in both games

Asked for 2026-12-30: the name is asked on the game's own keyboard, not on the app's plain screen (0151), and Majora gets
Ocarina's too, as it has none (it asks the console for one).

## Design
- Ocarina: its own keyboard comes back in its file select (`Dialog_Update`, decomp docs/file_select.md), which the patch holds
  shut today.
- Majora: the same keyboard, its layout, keys, cursor and moves, over Majora's file select, in answer to the console applet
  the game opens.
- Majora's pictures are drawn anew as SVGs to match Ocarina's (keys, panel, cursor, letters), so they need no Ocarina dump and
  every player gets the same; nothing of Ocarina's is shipped. They are checked side by side with Ocarina's own keyboard running.
- Kept from the app's screen in both: typing on a real keyboard, the pad, mouse and touch, the offered Link, Lonk or Lunk (0144),
  the prompts of the device in use, any screen shape.
- What is wrong with the app's screen is its look, a black screen that takes the player out of the game: the game's file select
  stays in sight behind the keyboard in both games.
- To be settled first by looking: whether Majora's is drawn by its patch or by the app over the held game.
- The app's plain screen goes once both work, unless something else still asks through it.

## Built (2026-12-31)
- Ocarina: the game's own keyboard is back and opens with the offered name (`patch/oot3d/new_name.cpp`). A real keyboard types on it
  (`typed_name.cpp` in the app and the patch: a character an update through the link block; Enter is OK or Yes, Escape Cancel or No).
- Majora: `NameKeyboard` in the app draws the same keyboard over the running game (`Hud::setOver`), from port-assets' `stone-keyboard`
  set. The patch asks for the name instead of the console (`patch/mm3d/asked_name.cpp`) and draws only file select's background
  meanwhile, so that the keyboard stands on its background, as Ocarina's does. It is the app's and not the patch's, as a real
  keyboard, the fingers and any screen shape reach it there.
- The app's plain screen is gone.
- Shown by `inputtest name-oot3d`, `name-mm3d` and `touch-name-mm3d`, and Majora's by the pad (both pages, Shift, Caps, Delete, Cancel, OK) in windows of 21:9, 4:3 and
  9:16. Ocarina's by the pad was seen in the harness only. Not tried: Master Quest's files, a real touch screen.

## Known
- Ocarina: `menu/<language>/name_entry00_parts00.ctxb` and `parts01` hold the keyboard's pictures, a pair for each language.
- Majora: no such pictures by name. `layout/Joker.Main.FileSelect.gar` holds a layout `NameEntry` with name borders and "name check"
  animations, not looked into yet: a leftover, or the box of the name given.
