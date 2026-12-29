---
id: 0134
title: "Keyboard, mouse and pad controls the player can change"
status: planned
created: 2026-12-25
---

# Keyboard, mouse and pad controls the player can change

A player's request, passed on by the coordinator 2026-12-25 (RecompLauncher report 229635, v0.14.1, Windows 11): a way to
change the keyboard and mouse controls. The app has none: its layouts are fixed tables in `app/src/pad_input.cpp`, printed
by `z3d --keys`. Not scheduled; when it is built is the user's to say.

## What it takes
- The tables (play's verbs and slots, the menus' and the by-name keys, the mouse's buttons, the pad's) read from the
  player's settings, with the present ones as the defaults, and a Controls page in the options that sets and resets them.
- Every prompt that names a key follows the choice. The setup draws key names into the prompts' sheets, so a changed
  key has to be drawn without setting the game up again (plan 0132's sheet is the place).
- A key used twice in the same mode is refused or swapped.
