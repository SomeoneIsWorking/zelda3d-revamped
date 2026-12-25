---
id: 0131
title: One folder for dumps, texture packs and mods
status: done
created: 2026-12-25
---

# One folder for dumps, texture packs and mods

Asked for 2026-12-25: the player chooses one folder, and the app looks through it for everything it can use, instead of asking
for a folder of each kind.

## Design

- One question ("Where are your games?"), on the first run and from the options ("Games folder"). The folder is looked through with
  the folders in it (`app/setup/base/player_tree`: 12 deep, no hidden or linked folders, not the app's own data, past what cannot be
  read), on a thread of its own while the window says so.
- It may be a whole drive or a downloads folder, so nothing in it is changed: only an archive that holds a base mod's code patch or a
  texture pack of ours, by the names in it (`archiveHolds`), is unpacked, and into `<user>/unpacked`. Before, every archive in the
  mods folder was unpacked beside itself.
- Of several dumps of a game, one the set can be made from is taken. The dumps found are kept in `folders.json` (`found`); a start
  looks only in the folder itself for a game still missing, and through all of it when none is known.
- A folder without a dump, chosen when dumps are known, is kept beside the first for its mods. Players with two folders from before
  keep both. `--roms` and `--mods` stay for launchers and the tools.
- Choosing a folder from the options makes the sets again, so what was added to it is taken in.
- A texture pack of another version no longer stops the setup: the set is made without it, and the line of progress and the log say so.
- On Android a folder is chosen under a name not in use, so one that is refused no longer takes the place of the one before. Mods
  there count only as archives, as before.

## State

- Tried on Linux, 2026-12-25: OoT3D set up from one folder that held the dump two folders down, a file that is no dump, the texture
  pack as a `.zip`, the base mod as a `.tar.gz`, damaged and unrelated archives and a folder that cannot be read. The two were
  unpacked into the app's data, the rest left alone, and the folder was as before. A `.zip` of 70,000 files is read too.
- Input tests: `first-run` (a folder above the dumps chosen, one with a mod alone kept beside it), `setup`, `setup-missing-mod`,
  `setup-different-mod`, `setup-archive`, `setup-wrong-dump`.
- Tried on the tablet, 2026-12-25: a folder on its shared storage chosen in Android's picker; the dump was found two folders down, the
  base mod unpacked from its archive with no download, an unrelated one left, and the game started. With the installed package the
  hand-over from the computer (0130) did as before.
- Not measured: how long the look takes in a drive of very many files.
