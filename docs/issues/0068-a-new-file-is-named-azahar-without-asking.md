---
id: 0068
title: "A new file is named AZAHAR without asking"
status: resolved
symptom: "MM3D never lets the player type a name for a new file"
state_items: S012
tags: mm3d,file-select,keyboard
created: 2026-12-18
updated: 2026-12-22
---

# A new file is named AZAHAR without asking

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211106`.

A new game takes the name AZAHAR; no name entry is shown. The picture shows black with a cut Return button at the bottom left.

Root cause: the game opens the console's software keyboard for the name, and the app registered only
the core's `DefaultKeyboard`, which draws nothing and answers at once with the console's user name.

Fix: `KeyboardApplet` (app/src/keyboard_applet.hpp) holds the game's request and `KeyboardScreen`
(app/src/keyboard_screen.*) asks the player: typed on the keyboard, or picked from a grid of keys
with the pad or the mouse. The game's length and character rules are checked before it gets the text.
The tools' hidden runs keep the stand-in. Seen 2026-12-22 (`inputtest name-mm3d`,
run on the Ally): the screen opens on New Game, takes a typed name, and the game saves the file.
