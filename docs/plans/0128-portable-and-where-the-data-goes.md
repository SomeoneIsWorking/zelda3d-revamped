---
id: 0128
title: A portable mode players can find, and a choice of where the data goes
status: in-progress
created: 2026-12-25
---

# A portable mode players can find, and a choice of where the data goes

Asked for 2026-12-25 on GitHub (issue 5, a Windows 11 player): a portable mode, and a folder off the C drive for the games' files. The
same request's wide picture is 0114.

## What there is

- Portable: a folder named `user` beside the program holds everything of the player's (settings, saves, the sets, downloads), on Windows
  and Linux's plain folder (`PackageFiles::user`). Nothing tells the player so. An AppImage and a macOS app cannot hold it.
- Without it the data is in `%APPDATA%\z3d` on Windows.
- The dump is read where it lies, on any drive; it is not copied. A set is 150 to 210 MB a game plus about 100 MB of menu pictures.
- A texture pack is linked into the set where both are on one drive, and copied (up to 2 GB) where they are not.

## To do, in this order

1. The README says how to make it portable: done.
2. The setup screen's choice on the first run: keep the data beside the program, or in a folder of the player's; moving what is there
   when it changes. The choice is built here in `setup-ui`, so that every port can offer it (agreed with the coordinator),
   as an addition that a port not using it does not notice.
3. The texture pack read where it lies instead of copied to the other drive.

## Design of the choice

- `setup-ui` gains a header of its own (`setup_ui/data_place.h`), without a window: where the data is (the portable folder beside the
  program when it exists, else the folder named by a small file in the usual one, else the usual one), and the record of a new choice.
- The app has its log, settings and window state open in the old folder while the player chooses, so a choice is only recorded; the
  program starts itself again, and the move is done first thing, before anything is opened. A move that fails leaves the old folder in
  use and says so.
- The screen shows where the data goes, with a button to change it, only for a port that asks for it: an optional part of `Config`
  and a function of `View` of its own, since a new `RequestKind` could break another port's `switch`.

## State (2026-12-25)

- Portable mode with the published v0.14.1 Windows package under Wine: with an empty `user/`, OoT3D was set up and started from it and
  `%APPDATA%\z3d` was never made. With a copy of `%APPDATA%\z3d` as `user/` the picker came up without asking for a folder or setting
  anything up, both games started, and OoT3D's save was in File 1 and played.
- The choice is in `setup-ui` 7ef9fbc and shown by the first run's screen and by the folders' options, for a package started on its own
  (not by a launcher, nor with `Z3D_APP_DATA`). Tried on Linux in a package's layout with real presses: a save moved to a folder chosen
  in the window, and from there to `user/` beside the program, the app starting itself again each time.
- Left: a try under Wine with the next package, where Windows starts the new process beside the old one; the texture pack (3).
