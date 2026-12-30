---
id: 0158
title: "Ocarina's own keyboard asks for a file's name in both games"
status: planned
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

## Known
- Ocarina: `menu/<language>/name_entry00_parts00.ctxb` and `parts01` hold the keyboard's pictures, a pair for each language.
- Majora: no such pictures by name. `layout/Joker.Main.FileSelect.gar` holds a layout `NameEntry` with name borders and "name check"
  animations, not looked into yet: a leftover, or the box of the name given.
