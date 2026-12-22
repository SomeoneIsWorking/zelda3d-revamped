---
id: 0098
title: "OoT3D: the ocarina screen takes no button"
status: resolved
symptom: "with the ocarina out, RB does not open the song list and A does not quit"
state_items: S001, S012
tags: oot3d,ocarina,input
created: 2026-12-22
updated: 2026-12-22
---

# OoT3D: the ocarina screen takes no button

Found 2026-12-22 on the Ally by `inputtest slots`, run paced: the D-pad's Down brings the ocarina out with its
prompts (A Quit, RB song list), then RB, A and B do nothing; the ocarina is still out a dozen seconds later. A probe
in `PadInput::readHost` shows each of them held about 0.15 s in what the app hands the core (RB `0x8000`, ZR; A `0x1`;
B `0x2`), so the press is lost past the app. Four runs of four. The same scenario's shots of 2026-12-10 (Fedora) show
RB opening the list and the song played, so a change since then did it.

## Cause

RB is sent as ZR, which OoT3D itself never reads: The One Screen reads it from the `ir:rst` service. That service
takes two clients at once (`IR_RST` in the core), and the patch was both of them: the free camera's C-stick reader and,
since dc4dd25 (2026-12-17), a second one for the right stick's switch of Z-target. The One Screen asks last and was
refused, so ZL and ZR never reached it. Read on the harness with the ocarina out (run p1):

- the core's log has `GetServiceHandle: called service=ir:rst -> ResultMaxConnectionsReached` during the boot;
- with ZR held, both of the patch's mappings of the service's memory hold `0x8000`, their addresses in the statics of
  `freeCamera` and `targetSwitch`, while The One Screen's own ZL and ZR words (0x64B65C) stay 0.

The C++ setup and the test on the Ally are not the cause: the harness shows it on this PC too, and the same setup
with the fixed patch works.

A second fault kept the song's slot from playing once the list opened again. A song's ocarina new on its button is
pressed once Link's hands are empty, and that test knew only 0xFF in `Player.heldItemId`. After a Bomb was used it
reads 0xFE with nothing in hand (run f5), so the press waited for good; a second press of the slot worked.

## Fix

- `patch/common/cstick.hpp`: one reader of the C-stick for the whole patch, `readCStick`, used by `free_camera.cpp` and
  `target_switch.cpp`; the patch is one client and The One Screen the other.
- `patch/oot3d/slot_items.cpp` `handsEmpty`: 0xFE is empty hands too.
- `inputtest slots` moves down to Epona's Song, as it says; it moved right, to the Sun's Song.

## Proof

- Harness, fixed: no refusal in the log; ZR reaches The One Screen and the screen goes 12, 9, 13, 14, 4 (the song
  list); A there puts the ocarina away (run f2). After a Bomb, the first press of the song's slot plays it (run f6). The
  C-stick still turns the free camera (run cam).
- `inputtest slots` on the Ally: the list open on Epona's Song, the song on the D-pad's Up, and Up playing it.
- MM3D has no such fault: its patch opens no `ir:rst` client, and `inputtest slots-mm3d` opens the list, puts the ocarina
  away and plays the Song of Time.

## Not shown

- Why A did not quit. `inputtest slots` on the Ally with a set from before the fix left the ocarina out after A and B
  again (2026-12-22); with the set made again from the fixed patch and nothing else changed it goes back to play. On
  the harness A quits with either patch.
- The right stick's switch of Z-target was not played again; it reads the stick the camera reads.
