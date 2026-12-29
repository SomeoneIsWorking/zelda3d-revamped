---
id: 0148
title: Started directly, the app sets everything up again after RecompLauncher did
status: open
symptom: "prepared in RecompLauncher it plays; the exe from File Explorer or Playnite does the whole setup again"
state_items: []
tags: app,setup,windows,recomplauncher
created: 2026-12-29
updated: 2026-12-29
---

# Started directly, the app sets everything up again after RecompLauncher did

Reported 2026-12-29 by a Windows 11 player of v0.14.1 (RecompLauncher report 242801, after 0147).

Cause, from the source: the launcher names a data folder in `RECOMPLAUNCHER_DATA`, and the app keeps all of a launched
run there (`app_config.cpp`). Started on its own it knows nothing of that folder and uses `user/` beside the program or
`%APPDATA%\z3d`. Each folder has its own sets, options and saves, so each is set up once. Whether the player's setup came
once or at every start is not known; at every start would be another fault.

The saves part ways too: the launcher's folder starts from a copy of the app's own when it has none, and nothing goes
back (`saves_copy.cpp`).

- The launcher's rules want nothing written outside its folder, so a launched run cannot leave a note of it where a
  direct start would look (0095).
- `--user "<the launcher's folder>"` on a direct start should share it; not tried.

To decide: whether a direct start should offer another place's data, and how it finds it.
