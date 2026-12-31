---
id: 0139
title: The games stutter now and then, Majora's Mask 3D on a phone too
status: investigating
symptom: "short stutters now and then in play, on more than one machine, MM3D on a phone among them"
state_items: []
tags: performance,pacing,android
created: 2026-12-29
updated: 2026-12-31
---

# The games stutter now and then

Seen in play on the maintainer's own phone, in Majora's Mask 3D, and reported by a player on Windows (RecompLauncher 234183). To be measured by the count of presents over 1.5 and 2 times the target
interval in play, and named by its thread and operation (shader and pipeline builds on first sight, texture loads, autosave).

Found so far, on the phone (Honor VKJ-NX9, 0.14.1, MM3D):

- The driver's pipeline cache is stored only when a game is closed. Android ends the app without closing it, so MM3D
  had none on the disk after days of use, and every start compiled its pipelines again in play. The core stores it
  now during play, five seconds after the last new pipeline.
- A draw whose pipeline waited in the queue behind the start's others waited for them all. It is built at once now.
- Still there: a pipeline never seen on the device is compiled as it is first drawn. The core logs each wait of 4 ms
  or more ("A draw waited N ms for its pipeline").

Found by counting late pictures in play (24a6b19a2 on; walking, camera and warps at real speed, in a hidden window):

- A finished picture was handed to the window only when the next draw sent the queued step on, up to a game tick later.
- It was handed over when it was done and the frame limiter waited afterwards, so the time a tick took to compute showed as
  uneven pictures: 30 ms, then 3 ms, while the average stayed near 60 a second.

Both are changed in the core (8e5cb4035): the step is sent on at once, and the picture waits for the limiter's time while the
GPU draws it. Old and new hand-over in one build, in turns, on the computer, 10 s windows at full speed, pictures the window
got more than 1.5 vblanks after the one before:

| | old | new |
|---|---|---|
| MM3D, in play | 33 to 258 a window | 0 to 4 |
| OoT3D, File 1 (a minute, start included) | 66 and 130 | 17 and 17 |

OoT3D on the Ally: 6 to 238 a window before, 0 to 5 after. Released in v0.15.1 (2026-12-30).

What is left late there is the game's own start and scene loads. A run beside heavy builds is slow in both ways: the late-frame
line then shows far less processor time than time passed, and such windows are left out.

On the phone since 2026-12-30 (0.15.1, core 9f19b02df), not started there yet. Not measured yet: the phone, the Mac and a real Windows PC with the new hand-over. A pipeline never seen before still stops a draw. In
0113 one present of 400 ms on the phone (OoT3D) was never explained. It stays open until it is played and judged.

## Majora's Mask 3D on the phone, from a session's log (2026-12-31, still 0.15.1)

- The game draws nearly everything with one vertex program that asks up to 11 bool uniforms what to do. As one shader the phone's driver
  (Adreno 722) takes 450 ms to build a pipeline of it, up to 1.2 s, and builds one at a time whatever thread asks.
- The phone had no stored driver cache, so each start queued all 1,021 pipelines known from earlier play, about 7 minutes of building, and each
  draw that needed one waited behind them: 450 to 650 ms, 11 in a row once, a freeze of 6.2 s.

Changed in the core (88be2e6a6):
- A vertex shader is made for the bool uniforms a draw really uses. Forty of the game's own pipelines built on the phone with no window: median 452 ms
  before, 134 and 139 ms after, 15.2 s in all against 7.2 s. The number of pipelines hardly grows (271 to 276 in the same test run).
- Pipelines known from earlier sessions are built on their own thread, one at a time on this driver, which stands aside while a draw needs one.
- What is built is stored 20 s after the first, so the next start has it (19bb31de0).

The shader lists of earlier versions are for the old shaders and start over once. To do: play on the phone with it and read its log; a pipeline never seen on
the device still stops a draw, for about 135 ms there (plan 0173).

## The phone's driver simulated on the Ally (2026-12-31)

A Vulkan layer between the app and the driver builds one pipeline at a time, each as long as the phone took for its vertex shader's size, keeps
its own account of what the driver's cache holds and names the driver as the phone's. Majora's Mask 3D from File 1 through Termina Field, the
Southern Swamp, Great Bay Coast, Ikana Canyon and West Clock Town, a bit over four minutes, with core 357bf58fd:

- First session, nothing known: 30 freezes of 0.1 s and more that were builds, 27.5 s in all, the longest 3.7 s (185 builds in play).
- Second session: one of 1.0 s (8 builds in play).

The first is still bad, so on a phone's driver (Qualcomm's and Arm's own) a draw does not wait any more: what is new is drawn once its pipeline is
built (1b515fa35). Quads still wait. To be seen on the phone. The Ally was shared and slow in these runs: they say nothing about the speed.

**Judged by the player, 2027-01-01:** leaving out what has no pipeline yet is not accepted; it trades the stop for a wrong picture. Plan 0173 builds
the pipelines before play and takes the leaving out away again.
