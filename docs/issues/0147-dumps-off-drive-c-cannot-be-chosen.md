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

Left: choosing a folder on a second drive seen on Windows; setup-ui's list offering the drives.
