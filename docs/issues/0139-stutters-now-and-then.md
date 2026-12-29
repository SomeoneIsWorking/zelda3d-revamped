---
id: 0139
title: The games stutter now and then, Majora's Mask 3D on a phone too
status: investigating
symptom: "short stutters now and then in play, on more than one machine, MM3D on a phone among them"
state_items: []
tags: performance,pacing,android
created: 2026-12-29
updated: 2026-12-30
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
