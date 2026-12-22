---
id: scene-skip
title: Press-Start scene skip (chests, doors, camera looks; OoT3D and MM3D)
status: in-progress
state_items: S004
created: 2026-12-03
updated: 2026-12-08
---

# Press-Start scene skip

User, 2026-12-03 (Fedora, OoT3D), in bug report 20261203-121224: a button to skip the chest opening,
like the cutscene skip. User, 2026-12-05 (Fedora), active list: more skips, such as the chest
opening.

Start skips the long fixed scenes the game holds the player in and plays over and over (a chest's
opening, a door, a switch's or an actor's camera look), as the cutscene skip
([cutscene-skip.md](cutscene-skip.md)) skips a scripted cutscene, in both games.

## Which scenes
Found by RE (what the game itself treats as "the player is held") and by play:
- What holds the player is one test in each game, the one the game uses to ignore the player's
  input and Start's pause: OoT3D's `Player_InBlockingCsMode` (0x35DB20), MM3D's `Player_Update`
  (0x204A04): `stateFlags1 & PLAYER_STATE1_IN_CUTSCENE` (0x20000000) or the player's `csMode` /
  `csAction` not 0, not dead (decomp/oot3d `docs/camera.md`, decomp/mm3d `docs/camera.md`).
- Scenes under it, timed by watching (ticks from A or the step to the player free or the text):
  - a chest's opening, both games: OoT3D's Kokiri Sword about 246, MM3D's South Clock Town red
    rupee about 200;
  - a small-key door: OoT3D's Bottom of the Well, 327 (unlock, chains, the door, the walk through);
  - a switch's look at what it opens: OoT3D's Dodongo's Cavern floor switch, 206;
  - by the same test, not timed one by one: every door between rooms, boss doors (the same door
    hold), an actor's look (a boss's entrance, a block or a chest appearing) and MM3D's mask
    transformations.
- Not under it, and not this skip's: scripted cutscenes (the cutscene skip), a text box (an
  NPC's item, the item's text after a chest; Quick Text), the ocarina, a scene change.

## Design
- Start, under the cutscene skip's switch ("Cutscene skip (Start)", `cutscene_skip`): one Start
  skip for every scene the game plays at the player. The chest's own switch (`chest_skip`) is gone.
- Skip entirely, not fast forward: in the frame Start is pressed the game's own `Play_Update`
  runs again, tick after tick, until the player is free, a text is up, a scripted cutscene starts
  or a scene change is asked; only then does the frame draw. The extra ticks see no presses.
- Between two such ticks the patch runs what the frame runs besides `Play_Update`:
  `Gameplay_Draw`'s / `Play_Draw`'s second update of the active camera while
  `View.updateCamera` is set, `View_Apply`, and on OoT3D `Camera_Finish`, which ends a camera look
  and frees the player. Without them a look never ends inside the skip. On MM3D also
  `Play_Main`'s `CutsceneManager_Update` and `CutsceneManager_ClearWaiting`, which start an
  actor's queued camera scene (a chest's item-get camera, which Link turns to face): without them
  Link turned to the main camera behind him and the item camera ended at his back
  (decomp/mm3d `docs/camera.md` "The cutscene manager"). And while any object of the play state
  is still loading, a sleep of 1 ms at a time (at most a second) with `Object_UpdateEntries`: a
  file read finishes only while the game thread sleeps, as between frames, so a mask
  transformation's form never loaded inside the skip and the skip spent its 600 ticks waiting
  (decomp/mm3d `docs/camera.md` "Loads inside the scene skip").
- When: Start pressed (its edge in the pad's held word: OoT3D leaves Start out of
  `buttonsPressed` during a camera look) while the player was already held when the frame's
  first tick began, so the game had ignored it. A bound of 600 ticks.
- Texts, since 2026-12-22 (issue 0088): pressed with no text up, the skip stops at the first one,
  which says what a chest held. Pressed at a text, it reads on: every tick with a box up sees A
  pressed, which turns the box's pages and lets its actor go on, until Link is free, for at most
  3600 ticks. A choice, an ocarina prompt or any state A does not answer stops it.
- One press for a scene of texts and scripts, since 2026-12-22 (issue 0088): when an actor whose texts
  are being read starts its script, the press goes on as the cutscene skip's (`join()`), and a text
  left up at that script's end is read on in turn. The script waits in its setup state for a while
  first (about 24 frames at Zelda's), and the cutscene skip waits with it.
- `patch/common/scene_skip.hpp` is the skip; `patch/<game>/scene_skip.cpp` supplies the game's
  layout and the steps between ticks (`betweenTicks`, which the cutscene skip's ticks share); `play_update.cpp` overrides `Play_Update` in both games and
  runs the ticks (MM3D's was a hook at its start; now an override as OoT3D's).

## Status
Proof (harness on the Ally, each run booted fresh: a savestate holds the patch's code as it was
saved). Shots in `scratch/lanes/more-skips/proof/`:
- OoT3D chest (`p-chest`, slot 1 booted, the Kokiri Sword chest by the void-respawn pokes of
  `chest.md`): A, Start in the slow opening; 0.1 s later Link holds the sword up, then the text,
  then Link free by the open chest.
- OoT3D small-key door (`p-door`, `scene.py entrance=0x0098 poke=0x587A34:05
  door=-410,0,-900,0,30`): A, Start 20 ticks in with the lock on the door; free 6 ticks later in
  the next room with the Skulltula ahead, keys 5 -> 4. Watched (`skip-door-watch`) the same door
  holds 327 ticks and ends in the same room.
- OoT3D switch (`p-switch`, `entrance=0x0004 stand=955,95,-919`): Start 30 ticks into the look
  at the shutter; free 2 ticks later standing on the pressed switch, the doorway open, as watching
  ends (`skip-switch-watch`).
- MM3D chest (`p-mchest`, a new file in South Clock Town, the chest at (426, 220, 566)): Start 20
  ticks after A; 20 ticks later the rupee is up and the text opening; after the text Link is free
  with 20 rupees in the same place as watching (`p-mchest-watch`).
- MM3D chest's camera (`sk-chest3`, `scratch/lanes/skips/chestcam.py`, one state watched and
  skipped, Start 30 ticks after A): from the skip's frame on the item camera (camera 1, setting 18)
  is active in front of Link; at tick 300 (the text) and after the text both runs show the same
  frame, eye (451.4, 284.7, 514.0) and Link's yaw 24803 in both
  (`scratch/lanes/skips/proof/mm3d-chest-sheet.png`, watched left, skipped right).
- MM3D door between rooms (`sk-mdoor`, Woodfall Temple's first door, warp 0x3000, Link at
  (0, -1185, 745), A): watched it holds Link to frame 89; Start at frame 30, free at 35 beyond the
  door, place equal to 0.1 and the same frame after (`proof/mm3d-door-sheet.png`).
- MM3D mask transformation (`sk-mmask2`, the Deku Mask poked onto Y in South Clock Town): watched
  Link is held to frame 400; Start at frame 20, free as Deku Link at frame 30, in the same place
  and facing (`proof/mm3d-mask-sheet.png`).
- MM3D switch's look (`sk-mswitch2`, `sk-mswitch3`, Ikana Castle's floor switch at
  (-543, 388, -1521)): the look at the hole runs inside the skip; the light on the pillar after it
  is a scripted cutscene, where the skip stops. Start again there (the cutscene skip) frees Link at
  frame 126 against 421 watched, standing on the switch with the same camera
  (`proof/mm3d-switch-sheet.png`).
- OoT3D boss door (`sk-oboss`, the Forest Temple's, boss key poked, Link in room 17 before it,
  A): watched Link walks through to frame 75 and the door leads into Phantom Ganon's lair; Start
  at frame 30 has him through at 50, the skip stops at the scene change, and from frame 375 on
  both runs stand at (-474, -193, -3040) with the camera's eye at (-494.0, -164.9, -3028.3)
  (`proof/oot3d-boss-sheet.png`).

## Left
- Actor looks (a boss's entrance, a block or a chest appearing): covered by the same test, not
  shown frame by frame yet.
- A look that runs into a scripted cutscene (Ikana Castle's switch) takes two Starts: the scene
  skip's, then the cutscene skip's once the script runs (`csCtx.state` 2; a press in state 1 is
  not taken).
