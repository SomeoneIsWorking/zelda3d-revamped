---
id: 0055
title: "OoT3D: resume where you saved"
status: done
created: 2026-12-15
---

# OoT3D: resume where you saved

The user (2026-12-15), paraphrased: a save should keep Link's scene, room, place and facing, and
loading it should put him back there instead of the game's usual restart point (his house, a
dungeon's entrance, the Temple of Time for the adult). This holds for every save the game makes,
as a Gameplay option, on by default, labelled "Resume where you saved"; off, the game's own
behaviour. Built from RE of the game's own save and respawn, no side file.

## Design
RE: decomp/oot3d `docs/save.md` ("Loading a file", "Respawn points", "Unused bytes").

- **Where it is kept**: a 16-byte record in `SaveContext.unused_EA4`, bytes the game saves,
  sums and loads with the file and never touches otherwise. It holds a marker, the scene, the
  room, the entrance, the place (whole units) and the facing, the file's save count as the write
  leaves it, and a check byte. It travels with the file, so a copied file carries its own.
- **Recording** (`patch/oot3d/resume_point.cpp`, from `Sram_WriteSave`'s entry, `hooks.s`
  `save_entry`): every write from play with `fileSelect` 0, which is the save prompt from Start,
  Game Over's save, autosave and the single-screen menus' Save. Link standing on the scene's
  own floor (`bgCheckFlags` ground bit, `floorBgId` `BGCHECK_SCENE`, not riding): his place,
  `shape.rot.y`, `roomCtx.curRoomNum` and `gSaveContext.entranceIndex`. In the air, in water, on
  a ledge, a ladder, a moving platform or a horse: the down point the game set for the room (what
  a void out returns him to), if it is for the same entrance. No record (the game's rule) during
  a cutscene, with a timer or a minigame running, when he is dead (Game Over), in a boss room,
  Ganon's tower's collapse, the two Ganon fights, a fairy fountain or a grotto (those exits go
  back by the return point the file does not keep). With the option off the bytes are left
  alone: the next save's count no longer matches an older record.
- **Loading** (from `FileSelect_LoadGame`'s return, `hooks.s` `load_game_return`, after the
  game's rule has set the entrance and cleared the respawn): with the option on and a record whose
  marker, check, save count and scene match the loaded file, the entrance and the down and return
  points are set to it and `respawnFlag` to 2, a grotto's exit: `Player_Init` stands Link at the
  point facing the same way and the first room is the point's room. The void out's flag (1)
  would take a heart. Dungeons resume in the room: their room, switch, chest and clear flags are
  saved with the file; the Water Temple's water level is among its switch flags. What only lives
  in play is lost as with a void out or Farore's Wind: temporary switches, pushed blocks.

## Status
Built (record, load, option) and seen on the local Fedora harness, 2026-12-15, file 1 of the
player's copy; "restart" is Quit on the save prompt's second page (back to the title) and, apart
from it, `loadstate` of a state taken two seconds after boot, before the game reads its files.
- Kokiri Forest (`oot-rs3`): saved at (177.6, -65.0, 717.8), yaw 0x0F38, room 0, away from
  Link's house; after Quit and after the restart the file loads there, (178.0, -65.1, 718.0),
  yaw 0x0F38, room 0, health 0x30 kept. A void out after it returns him to the same place with
  the game's usual heart lost (the down point is the resume point).
- Deku Tree, basement room 5 (`oot-rs5`): saved at (-1229.5, -877.6, 1034.0), yaw 0x14AB; loads
  in scene 0, room 5, (-1229.0, -877.7, 1034.0), yaw 0x14AB, both ways.
- Option off (`oot-rs6`, `--option resume_where_saved=0`): the same Kokiri Forest save loads in
  Link's house (scene 0x34, (1, 0, 95)), the game's rule, both ways; a write watch on the record
  bytes saw only the game's whole-block copy and clear.
- Gohma's room (`oot-rs7`): no record is written and the file loads at the Deku Tree's entrance.
- The first build used the void out's `respawnFlag` 1, which cost a heart on every load
  (`oot-rs2`, health 0x30 to 0x20); the grotto exit's 2 costs nothing.
- Not shown: Game Over's save, an adult save, the fallback to the room's point when saved off
  the ground.
