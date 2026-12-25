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
- With no dump known, the app looks there at its start (`app/src/handed_dumps_android`): the dumps of our games move to
  `<user>/dumps`, which becomes the dump folder. The check is the setup screen's. A move is a rename, so a dump is held once.
- A refusal goes to the computer and on the setup screen (`FolderSetup::run`'s `refused`).
- An app that has its games leaves the folder alone.

## State

- Tried on the tablet from a fresh install, 2026-12-25: a file that is no dump refused, with the reason on the computer and on the
  setup screen; OoT3D's dump (512 MB) taken by a rename, then the game set up from it and started.
- The game's own set is still made on the device, by the first press on "Set up from your game" (under half a minute for OoT3D on the
  tablet, with a download).
