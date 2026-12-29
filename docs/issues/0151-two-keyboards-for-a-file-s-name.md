---
id: 0151
title: The two games ask for a file's name with different keyboards
status: open
symptom: "OoT3D shows its own keyboard for a new file's name, MM3D the app's"
state_items: []
tags: app,oot3d,name-entry
created: 2026-12-29
updated: 2026-12-29
---

# The two games ask for a file's name with different keyboards

Reported 2026-12-29. MM3D asks the console for its keyboard, which the app answers with its own screen
(`app/src/keyboard_applet.hpp`, `keyboard_screen.*`). OoT3D draws a keyboard in its file select (`Dialog_Update`, 0x427CC0;
decomp docs/file_select.md), which the app never sees.

To do: OoT3D's file select asks the app too. Where its dialog opens for a name, the patch asks through the slot link and
holds the dialog; the app shows the same screen, and its answer goes in as the name being entered (0x55BE4C, UTF-16) with
OK, or Cancel closes the dialog. The offered name (0144) then comes from `offered_name.*` for both, and
`patch/oot3d/new_name.cpp` goes. Physical keys, pad and touch are the screen's as in MM3D.
