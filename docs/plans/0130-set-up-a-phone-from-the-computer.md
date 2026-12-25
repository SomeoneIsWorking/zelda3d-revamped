---
id: 0130
title: An Android device is set up from the computer, dumps included
status: done
created: 2026-12-25
---

# An Android device is set up from the computer, dumps included

Asked for 2026-12-25: an agent puts a game on the phone with its files, and nobody has to touch the screen. The shared way is
android-port's `set-up` (its `docs/remote-setup.md`; re-harness plan 0014).

## Design

- The computer leaves the dumps in `handed/` in the app's folder on the shared storage, which is the player's data folder here.
- The app looks there at its start (`app/src/handed_dumps_android`): the dumps of games it has none of move to `<user>/dumps`,
  which becomes the dump folder. The check is the setup screen's. A move is a rename, so a dump is held once.
- It then sets those games up by itself; a player who picks a folder on the screen keeps the button. Only then does it remove
  `handed/`: the tool closes the app on that. A start cut short leaves the folder, and the next one goes on.
- A refusal or a failed set-up goes to the computer, and with no dump known on the setup screen (`FolderSetup::run`'s `refused`).
- A dump folder of the player's own choice is left alone, and the files with it.

## State

- Tried on the tablet from a fresh install, 2026-12-25: a file that is no dump refused, with the reason on the computer and on the
  setup screen; OoT3D's dump (512 MB) taken by a rename, then the game set up from it and started.
- Tried again there from a fresh install, 2026-12-25, with no press at all: both dumps (1.5 GB) handed over, both games set up in 32 s
  (OoT3D 19 s, MM3D 13 s, downloads included), then the tool closed the app.
- Not tried: a set-up that fails (no network) reaching the computer.
