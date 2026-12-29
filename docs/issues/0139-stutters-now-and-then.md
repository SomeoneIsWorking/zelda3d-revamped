---
id: 0139
title: The games stutter now and then, Majora's Mask 3D on a phone too
status: investigating
symptom: "short stutters now and then in play, on more than one machine, MM3D on a phone among them"
state_items: []
tags: performance,pacing,android
created: 2026-12-29
updated: 2026-12-29
---

# The games stutter now and then

Reported by a player on RecompLauncher (234183). To be measured by the count of presents over 1.5 and 2 times the target
interval in play, and named by its thread and operation (shader and pipeline builds on first sight, texture loads, autosave).

Found so far, on the phone (Honor VKJ-NX9, 0.14.1, MM3D):

- The driver's pipeline cache is stored only when a game is closed. Android ends the app without closing it, so MM3D
  had none on the disk after days of use, and every start compiled its pipelines again in play. The core stores it
  now during play, five seconds after the last new pipeline.
- A draw whose pipeline waited in the queue behind the start's others waited for them all. It is built at once now.
- Still there: a pipeline never seen on the device is compiled as it is first drawn. The core logs each wait of 4 ms
  or more ("A draw waited N ms for its pipeline").
