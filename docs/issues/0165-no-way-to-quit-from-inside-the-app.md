---
id: 0165
title: No menu has a way to quit the app
status: resolved
symptom: in fullscreen nothing on screen says how to quit, and neither the options nor the title picker has a Quit
state_items: S012
tags: [menus, title-picker, options, input]
created: 2026-12-31
updated: 2026-12-31
---

# No menu has a way to quit the app

Asked 2026-12-31 on GitHub issue 7 by a player of v0.16.1. Closing the window was the only way out: in fullscreen that
takes the desktop's own shortcut, and a pad has none.

## Fix

- The options' System tab ends with "Quit", over a game and on the title picker. Up from the first row reaches it.
- The title picker's hint line has "Quit": Esc on the keyboard (Back on Android), B on a pad, or a click on it.
- Over a game "Quit" and "Choose another game" say that unsaved progress is lost.

All of them close the app as closing its window does.

Shown by `inputtest picker` (from a game's options) and `menu-pad` (Esc on the picker; B was seen too). For v0.18.0.

The first draft of v0.18.0 quit on the B that had just closed the options over the picker (`first-run-appimage` on the Ally): the picker went on
with the buttons as they were before the options opened. It takes them anew now.
