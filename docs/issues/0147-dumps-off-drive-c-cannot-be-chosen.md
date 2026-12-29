---
id: 0147
title: On Windows, game files on another drive than C: cannot be chosen
status: investigating
symptom: "Windows setup only shows drive C:, a ROM on D: cannot be reached"
state_items: []
tags: app,setup,windows
created: 2026-12-29
updated: 2026-12-29
---

# On Windows, game files on another drive than C: cannot be chosen

Reported 2026-12-29 by a Windows 11 player of v0.14.1 (RecompLauncher report 242801, no log).

Cause, from the source: v0.14.1 lists folders itself (`folder_browser.cpp`). The list opens in the user's folder and
its way up ends at that drive's root; nothing in it names another drive.

Since then the system's own folder window asks (0129), which shows every drive. Its stand-in, setup-ui's list
(`src/file_list.cpp`, shown where the system's window fails), ends at the root in the same way: that is
setup-ui's to mend, for every port with it.

For v0.14.1, `--roms "D:\folder"` on the command line should name the folder without the list; not tried on Windows.

setup-ui 38dcec3 lets its list go up to the drives. Its pin moves after v0.15.0; `ChooserText` then has a new word,
`drives`.

Seen 2026-12-29 with v0.15.0's Windows package under Wine, in KWin: the system's folder window opened, `D:\3DS` was taken
and both games were found. Inside Gamescope the same window takes neither mouse nor keys (Wine's, so a Windows build
in a Steam Deck's game mode); why is not known.

Left: a real Windows PC, which the player can say; the new pin.
