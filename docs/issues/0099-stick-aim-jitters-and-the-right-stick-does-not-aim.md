---
id: 0099
title: "Aiming with a pad: the left stick jitters and the right stick does nothing"
status: investigating
symptom: "in first person or with an item aimed, the left stick turns the aim unevenly and the right stick not at all; the arm holding the Slingshot flickers while the aim turns fast"
state_items: S012
tags: input,aim,interpolation
created: 2026-12-22
updated: 2026-12-25
---

# Aiming with a pad: the left stick jitters and the right stick does nothing

Reported 2026-12-22 from the last session on the Fedora desktop, played before the new picker; which game is not said.
Both games have both faults.

## Cause

Measured on the harness frame by frame (Ally, 800x480 captures, a stick held at 20000 of 32767):

- **The game's tick is even.** A held stick turns `focus.rot` by the same step each tick: 107 units (0.59 degrees) in
  OoT3D, 115 in MM3D, 435 at a full push. A push of 12000 gives 3 or 4 units, next to nothing.
- **The view between ticks is even.** With interpolation on the background moves 3.0 pixels on every present (off: 0
  and 6.1 in turn, the 30 Hz of the game).
- **The item in hand is not.** While the aim turns up or down, the Slingshot and the arm jump 2.8 pixels to and fro on
  every present in OoT3D, the bow 1.5 to 1.9 in MM3D; 0.02 with interpolation off, and in yaw 0.1. The player's
  update puts the look's pitch on his upper body and his draw reads it; the in-between drew the newer tick's against a
  view half way. The mouse's aim had it too.
- **The right stick** is not read in either game's look (0.00 pixels).
- Held off centre, the circle pad takes a new base for the look every tick, so the mouse did nothing while it was held.

## Fix

- The interpolation's actor track blends the player's head and upper body turns (`limbs`).
- Both sticks turn the aim through the gyroscope samples the mouse uses (docs/app.md "Stick aim"), up to 120 degrees a
  second, with the mouse and each other. The game's stick invert holds for both.
- The first build of it lost every other tick: a steady turn had been taken for one past a limit of the look in the part of a tick
  before the view follows, and dropped. A limit now counts after three frames, for the mouse too.

## Seen after it

The same harness runs (OoT3D's Deku Tree, MM3D's South Clock Town; presents at 60 a second, interpolation on):

| | OoT3D before | OoT3D after | MM3D before | MM3D after |
|---|---|---|---|---|
| Left stick 20000, units a tick | 107 | 225 to 228 | 115 | 225 to 228 |
| Right stick 20000, units a tick | 0 | 223 to 230 | 0 | 223 to 230 |
| Either stick 10000, units a tick | about 0 | 31 to 34 | about 0 | 31 to 34 |
| Full push, degrees a second | 72 | 120 | 72 | 120 |
| Look, left stick right, pixels a present | 3.0 | 6.5 to 6.6 | 3.4 | 6.3 to 6.5 |
| Look, right stick right, pixels a present | 0 | 5.7 to 5.9 | 0 | 5.9 to 6.1 |
| Item in hand, aim going up, pixels a present | -2.8, +2.8 | within 0.08 | -1.9, +1.8 | within 0.13 |

Both sticks at once add up (454), opposite ones cancel (0), a stick and the mouse add up, the down limit stops the turn
and the way back starts at once. The invert choices of MM3D turn each axis for both sticks; OoT3D's byte turns the
pitch, its mirrored world the yaw, and with its motion aiming off both sticks turn the look by 107 units a tick. In third
person the right stick turned the camera and not the look.

In the window at the game's own speed `inputtest aim-stick` and `aim-stick-mm3d` pass (nine presents in ten within a
quarter of the middle step, the item within half a pixel), and so do the `aim*`, `fire*`, `camera*` and `interp*`
scenarios. Without the limbs' blend both fail on every present of the item in hand (2.8 and 1.7 pixels to and fro). With the right
stick left out of the aim both fail at "right stick right", 0.00 pixels. A machine too busy to run the game at its speed fails them too (once,
at 0.48 of it): the log's `pacing` lines tell.

Not run: a real pad (its noise was not measured; what rests under 0.12 is nothing), a real display's pacing, the
hookshot, the boomerang and OoT3D's bow.

## The arm flickers while the aim turns fast (reopened 2026-12-24)

Reported again 2026-12-24 (Mac, v0.13.0, the Slingshot and a mouse in the Deku Tree); this record had been closed on a slow,
steady stick with one present in ten allowed to differ, which could not show it. A film of the Mac at 60 a second
has another arm, higher and with the sleeve and body, in every other frame of a fast turn.

Reproduced on the harness (Ally, OoT3D, the Deku Tree, mouse moves of 60 to 500 counts a tick, all 204 presents looked at): every
in-between of a tick in which the aim's pitch moves one way draws the other arm; turning only sideways none.

**Cause.** `Player_Draw` (0x4BF618) draws the first-person arms only while the player's focus, his head, is close before the
view's eye: its depth in the view's projection (play + 0x5BB4) under 5.5 for the child, 7.7 for the adult, against a steady 5.00 in every
real frame. Otherwise it draws his whole body. His draw then moves the focus to his head
(0x4C1CF8), and the draw's second camera update makes the view from that. The in-between took the view the draw had
left and the focus it had started from, a tick older. The head moves up to 2 units a tick as
the pitch turns, and turning up put the older one far enough before the eye to pass the limit.

**Fix.** Where the draw ran the camera again, the actor track takes the player's focus as the draw left it
(`app/src/actor_track.cpp`), so view and focus are of one moment.

**Seen.** The same turns: 0 of 204 presents with another arm. `inputtest aim-turns` and `aim-turns-mm3d` turn an aimed item fast up, down, round
and both at once in the window and compare every present with its two neighbours, no exceptions; on the
recording from before the fix the comparison finds 48.

Both pass in the window (218 presents or more each; the view rests between two ways, as the present it turns back at is unlike both
its neighbours by itself).

Not seen yet: the Mac with the fix; the hookshot, the boomerang and OoT3D's bow, which take the same way through the draw.

## A smaller jitter is left (2026-12-25)

Reported from the Mac with the fix above in (f93e5e0): the arm still jitters a little; it should stand still before the camera.

**Cause.** Read from the harness's record of the fast turns (99 ticks, up to 38 degrees each): in the game's own frames the arm
does stand still, the head 10.999 units before the eye and 6.300 over it in every one. The in-betweens did not keep that.
Head, eye and arm run on an arc about the body as the look turns; the replay's draw turned the arm along it while the
blended eye took a straight way between the ticks. The arm so stood up to 0.4 units nearer in every other present (0.08 in a turn of 15
degrees a tick, 0.02 in one of 6), with about 5.5 units between it and the eye.

**Fix.** While the draw runs the camera again (first person, an aimed item) the in-between's eye rides on the
player: it turns with the look's yaw about where he stands and with its pitch about the joint the two ticks' eyes give (`blendCarried`,
app/src/motion_blend.hpp).

The picture's up turns with it: blended straight it tilted the in-between by 0.17 degrees in a turn of 10 degrees sideways and 4 up a tick,
0.32 in one of 25 and 3.

**Seen.** The same 99 turns through the new code: 0.001 units at most. In the running game (harness, Ally, OoT3D, the same fast mouse
turns, 204 presents 800 wide) the Slingshot's red tip against the middle of its places in the presents before and after:

| | Middle | Nine in ten under | Most |
|---|---|---|---|
| Before | 0.98 px | 1.85 px | 7.48 px |
| Eye on the arc | 0.11 px | 0.47 px | 1.01 px |
| Up turned too | 0.06 px | 0.22 px | 0.89 px |

Both games take the same way. Not seen yet: the Mac; the hookshot, the boomerang and OoT3D's bow.
