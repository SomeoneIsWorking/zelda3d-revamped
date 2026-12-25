---
id: 0129
title: Folders are chosen in the system's own window
status: in-progress
created: 2026-12-25
---

# Folders are chosen in the system's own window

Asked for 2026-12-25: choosing a folder is the system's job, not the app's. It is always asked, also when a pad is in use:
openSU is to answer such requests itself, in a chooser a pad can work, and Android's picker is the system's already.

## Design

- setup-ui's `View::choose` (shared by the ports, for files too) opens SDL's folder window; `app/src/folder_setup` calls it
  for the games, the mods and the player's data. On Linux that is the desktop
  portal's file chooser (`org.freedesktop.portal.FileChooser`, with `directory`), else `zenity`; on Windows and macOS their own.
- Where SDL says that the system has no such window, setup-ui shows its own list on the setup screen, which a pad alone can
  work. It took the place of the app's own (`folder_browser`, removed), so all ports share one.
- Input tests run with `SDL_FILE_DIALOG_DRIVER=none`, so that no window opens on the desktop of whoever runs them; they walk the list.

## State

- Tried on Linux in a package's layout with a stand-in for `zenity`, which SDL starts as it would the real one: closed without a
  choice, the player's data moved to a folder and then beside the program, a games folder without a dump refused.
- Left: seen on Windows and macOS with the next packages.
