---
id: oot3d-faster-push-climb
title: Faster block pushing and climbing
status: done
state_items: S006
created: 2026-12-03
updated: 2026-12-08
---

# Faster pushing and climbing

User, 2026-12-03 (Fedora, OoT3D), in bug report 20261203-121224: another mod they meant to ask
for, faster pushing and faster climbing. User, 2026-12-05 (Fedora), active list: faster climbing
and faster pushing mods.

Pushing blocks and climbing (ladders, vines, ledges) at a faster rate, each an option.

## Design
- Two switches in Gameplay, both on by default: "Faster block pushing" (`faster_push`) and
  "Faster climbing" (`faster_climb`).
- Pushing: `ObjOshihiki_Push` is overridden (`patch/oot3d/block_push.cpp`) and runs the game's
  steps with twice its acceleration and top speed and half its pause between pushes; the block
  still stops at the game's 20 units, settles home and checks its floor and wall the game's way.
  `Player_Action_PushBlock` runs the game's, then holds Link's walk at the block's doubled top
  speed so he stays on it. Pulls keep the game's pace: Link's pull animation sets how fast he
  backs away.
- Climbing: `SkelAnime_Update` is overridden (`patch/oot3d/climb_speed.cpp`): when the skeleton
  is the player's and his action is a climb (`Player_Action_Climb` on ladders and vine walls,
  `Player_Action_ClimbOntoTop` over their top, `Player_Action_ClimbOntoLedge` up from hanging on a
  ledge), the game's update steps the animation at twice the speed the action set, and the action's
  own speed is put back. The animation moves Link, so he climbs twice as fast and every rung, the
  top and the bottom are the game's. Every other skeleton runs the game's update as it is.
- The guest's names, fields and constants are in decomp/oot3d `docs/player.md`.

## Progress
- 2026-12-08, harness on the Ally, each from one savestate with the option off, then on, the same
  input: pushing the Deku Tree basement's block south along its trench (entrance 0, room 5; A
  grabs, the stick pushes), Link moves 4 units each 0.1 s off and 8 on, with shorter pauses, and
  at the same tick the block is further down the trench; climbing the Deku Tree's first ladder,
  Link is at the top at step 18 of 0.1 s on and step 32 off, and every rung and the pull over the
  top are the game's. The options menu lists both rows under Gameplay, on by default. Frames:
  `scratch/lanes/pushclimb/` (`push-20-off-vs-on.png`, `climb-10-off-vs-on.png`,
  `climb-20-off-vs-on.png`, `menu/`).
- 2026-12-14, two reports from Fedora: chests in the Deku Tree and Kokiri Forest would not open,
  and A read "Down". The override put the action's speed back after each step, so the game's
  on-frame test, which looks back one step of the speed, saw half the step taken and missed the
  frame where the pull onto a ledge (`Player_Action_ClimbOntoLedge`, 0x4C87F0) clears
  stateFlags1's ledge bits (0x6000). Link stood idle with them set, and no chest offered its item.
  The doubled speed now stays on the animation while the climb runs (`climb_speed.cpp`, `Doubled`).
  Harness on the Ally, the Deku Tree lobby's ledge (teleport 309,308,-240): after hanging and
  pulling up, stateFlags1 reads 0 and the lobby chest opens (`scratch/runs/ledge-open`). The
  0x4000 way in was not reproduced directly.
- 2026-12-22: Hyrule Castle's crates (`Bg_Spot15_Rrbox`) are pushed faster too
  ([0087](../issues/0087-faster-pushing-does-nothing-on-hyrule-castle-s-crates.md)); checked on a state's memory, not yet in frames.
- Not shown in frames: a vine wall (the same `Player_Action_Climb`) and the pull up from a ledge
  (`Player_Action_ClimbOntoLedge`).
