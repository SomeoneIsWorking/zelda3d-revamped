---
id: oot3d-chest-skip
title: Skip a chest's opening (Start)
status: in-progress
state_items: S004
created: 2026-12-03
updated: 2026-12-05
---

# Skip a chest's opening

User, 2026-12-03 (Fedora, OoT3D), in bug report 20261203-121224: "also need a button to skip chest
opening like cutscene skip". User, 2026-12-05 (Fedora), active list: "More skips like chest
opening".

A button skips a chest's opening scene to the item's get, as cutscene skip skips a cutscene, with
its own option beside it.

## Design
- Start, as the cutscene skip. Its own switch, "Chest opening skip (Start)" (`chest_skip`), on by
  default, beside "Cutscene skip (Start)" in Gameplay.
- Skip entirely, not fast forward: in the frame Start is pressed the game's own `Play_Update`
  runs again, tick after tick, until the item's text is up, and only then does the frame draw.
  Every actor, the light, the camera, the fanfare's start and the item's grant run as watching
  would; nothing is set by us. The extra ticks see no presses (the frame's Start was the first
  tick's).
- When: from the tick the player opens a chest (`Player.stateFlags1` gains
  `PLAYER_STATE1_GETTING_ITEM` while a chest's `openStep` is 1 or -1) until the text shows; a
  transition stops it. Start at any other time is the game's. Both the slow opening (a new item)
  and the kick count.
- `patch/oot3d/chest_skip.cpp` owns it; `play_update.cpp` asks it after each tick whether to run
  another. The RE is decomp/oot3d `docs/chest.md`.

## Status
OoT3D done; MM3D not started.

Proof (Kokiri Forest, the Kokiri Sword chest, from the state of bug report 20261203-121224 with
the chest's flag and the sword's bit cleared and Link put back in front of it by a void-out
respawn): `loadstate:<report>/state.state wait:4 a wait:1 a wait:1 a wait:2
poke:play+0x2238,00000000 poke:0x587A0E,0011
poke:0x588E48,008068c39a193a4300e00a450000ff0d11020200 poke:0x588E44,01000000 warp:0x0211 wait:8`,
then `savestate`:
- `chest-skip4`: A, then Start 30 ticks into the slow opening. Shots two vblanks apart: the closed
  lid as before Start, then Link holding the Kokiri Sword up over the open chest with the text box
  fading in, "You got the Kokiri Sword!"; no frame of the lid opening between. Two A presses close
  it and Link stands free beside the open chest.
- Watching instead (`chest-watch2`) the text opens about 246 ticks after A. After the text is
  closed, the save context of the skip and of watching differ only in the counter at +0x15B4,
  as with the cutscene skip.
- Real time (`chest-skip-rt`, paced, Start held 0.15 s 1.5 s after A): the frame after Start
  shows the sword held up, the text 0.5 s later. Running the ~210 remaining ticks inside that
  frame holds it about a quarter of a second (46 of 60 vblanks shown in the second around it).

## Left
- MM3D's chests: the same skip in `patch/mm3d/`. Its `updatePlay` is a hook at Play_Update's
  start (`hooks.s`), not an override, so it cannot run the game's update again: first make it an
  override that calls the game's Play_Update (as OoT3D's `play_update.cpp`), its own commit.
  Then from decomp/mm3d: EnBox's opening step (N64 MM's `unk_1EC`) and the player's
  getting-item bit in `PLAYER_STATE_FLAGS_1` (+0x11DB0), read live on a chest with a new item;
  the chests are actor category 11 (`actorCtx` +0x10, 0xC a list, `Actor.next` +0x134).
- Other long fixed scenes of the same kind (locked and boss doors' unlocking, item-get from NPCs
  is text and quick text already) are not asked for yet.
