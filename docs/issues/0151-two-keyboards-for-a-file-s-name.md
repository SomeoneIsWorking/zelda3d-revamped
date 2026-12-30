---
id: 0151
title: The two games ask for a file's name with different keyboards
status: resolved
symptom: "OoT3D shows its own keyboard for a new file's name, MM3D the app's"
state_items: []
tags: app,oot3d,name-entry
created: 2026-12-29
updated: 2026-12-30
---

# The two games ask for a file's name with different keyboards

Reported 2026-12-29. MM3D asks the console for its keyboard, which the app answers with its own screen
(`app/src/keyboard_applet.hpp`, `keyboard_screen.*`). OoT3D draws a keyboard in its file select (`Dialog_Update`, 0x427CC0;
decomp docs/file_select.md), which the app never sees.

Fix: OoT3D's file select asks the app too. Where its dialog opens for a name, `patch/oot3d/asked_name.cpp` holds it with
nothing made of it and asks through the slot link (`name_asked`); the app shows the same screen (`AskedName`, whose two kinds are
the console's applet and the link), and its answer goes in as if the letters had been entered and agreed to, so the game writes the
file and says so with the name in its boxes. Cancel closes the dialog as the game's own does. The game's question whether
the name is right is left out, as OK has just said so. The offered name (0144) comes from `offered_name.*` for both games, Master
Quest's three files apart. Without the app (the set played in Azahar) the game's own keyboard comes up, offering Link.

Shown by `inputtest name-oot3d` (Lonk offered beside a Link, cancelled, typed over, the file made and chosen) and `name-mm3d`.
Not tried: a new Master Quest file, and OoT3D's by pad or touch, which the screen handles as for MM3D.

Replaced by plan 0158: OoT3D's own keyboard is back, and MM3D's is one that matches it.
