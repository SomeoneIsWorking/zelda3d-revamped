---
id: 0095
title: "Listed on RecompLauncher"
status: in-progress
created: 2026-12-22
updated: 2026-12-23
---

# Listed on RecompLauncher

Asked for 2026-12-22 (relayed by the coordinator): the app is to be listed on RecompLauncher, fit it
as its guide asks, and be compared with the listed ports of the same two games. For the next
release, after the setup is in the app (plan 0030), whose packages change with it. The rules are
the `port-release` skill's, section RecompLauncher; the website is the coordinator's.

## What it needs
- `recomplauncher.json` at the top of the repository, where Quiver Launcher reads it (it also shows the README
  as the page of the game, so its opening is written for players), and copied into every download, valid against the launcher's schema: a pack of two
  `games`, each with its own dump as a required input (`check.ids`: the title), its `args` and `saves`.
- A start straight into one game, and the dump the launcher hands over taken as the player's.
- Everything written goes under `RECOMPLAUNCHER_DATA` when it is set, caches in its `cache`.
- When that folder holds no saves yet and the player has some from the app on its own, it starts from a copy of them:
  never over a save that is there, never half a copy (made aside, then moved in), the originals untouched.
- `RECOMPLAUNCHER_MODE=bigpicture` starts full screen; `RECOMPLAUNCHER_PAD` picks the first pictures of
  buttons.
- The main options under `settings`, their ids and order kept for good.
- The AppImage tested unpacked, started by its `AppRun` with `APPIMAGE` unset.

## Progress
Built (2026-12-22); how it works is in [app.md](../app.md), "Started by a launcher".
- `recomplauncher.json`, copied into each download by `tools/z3dmods/launcher_file.py`, which refuses to package
  a setting the kit's option manifests do not have.
- `--play`, `--oot3d`/`--mm3d <dump>`, `--mods` and `--prepare`; the data folder and its `cache`; the saves copy
  (`app/src/saves_copy.cpp`), done before anything else of a launcher's start; big picture.
- The CRC32 and size of each game's dump (asked for 2026-12-22, for every port), kept in `sets/<game>.json` and
  shown on the setup screen, in the README and as `dumps` in `recomplauncher.json`, which cannot drift apart: packaging
  refuses it. They are of the player's own decrypted dumps, computed twice, and match
  No-Intro's list of 2026-11-14. A file that differs still plays, and the launcher only leaves out its badge.
- The other USA edition of each game (OoT3D Rev 1, MM3D before Rev 1) is refused by its code, by name; the README
  and the launcher's help say so.

Not as the guide or this plan has it:
- The guide says not to copy old files at the first start; this plan asks for the saves, so they are copied. The
  launcher's own cloud restore may then find the folder not empty.
- `RECOMPLAUNCHER_PAD` is not read: the kit has no PlayStation pictures of buttons to choose.
- A pack in an archive in the player's own packs folder is unpacked beside itself, outside the data folder.
- OoT3D prepared before MM3D's dump is known lacks what is made from MM3D until its set is made again.

Checked 2026-12-22 on Linux, from the unpacked AppImage's `AppRun` with the launcher's variables set and
`APPIMAGE` unset, hidden and silent, on a copy of a player's saves:
- `recomplauncher.json` is valid against the launcher's schema.
- `--set-up` and `--prepare` make both sets and write nothing outside the data folder; prepared again there is
  nothing to do; another packs folder makes the set again; a wrong dump says so (status 1, and 3 from `--play`);
  saves that cannot be copied end the start (status 4).
- Both games start straight, with the copied saves in their file select. Big picture fills the screen though
  `window.json` says windowed, and leaves that file as it was. The first pictures of buttons are Xbox ones.
- While a game runs the app writes nothing outside the data folder; the graphics driver keeps its own shader cache in
  the player's `~/.cache`, as for every game.
- The setup screen with the CRC32 list fits, asked first, after a refused folder and asked again, at 1280x720, 854x480
  and 780x360.
- The saves copy alone, on made-up folders (nine cases): whole, never over a save, a cut-off copy thrown away, nothing
  left after a failure, the originals unchanged.

Left:
- The Windows package builds and holds the file, but was not started there; the macOS one was not built.
- The start from RecompLauncher itself, once a release holds this.

## What the others offer
HD texture packs (ours too, the player's own), custom player models, a jump button, a field-of-view
control, a Wii U style HUD, a multiplayer randomizer. None but the first is ours and none is
decided; each is in [ideas](../ideas.md).
