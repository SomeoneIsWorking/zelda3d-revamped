---
id: 0116
title: "Touch: Skip tapped over and over opens the save screen"
status: investigating
symptom: "tapping the touch screen's Skip button repeatedly in a cutscene leaves the save prompt open once play is back"
state_items: S012
tags: touch,android,hud
created: 2026-12-24
updated: 2026-12-24
---

# Touch: Skip tapped over and over opens the save screen

Reported 2026-12-24 (phone, OoT3D).

## Cause

Skip is the 3DS's START, which in play opens the save screen. The button stood in the whole time the HUD was
hidden, and the HUD comes back later than Link can move: a tap in between was play's START. A tap also counts for
100 ms after the finger is up, which could reach into play.

## Fix

- In a loaded file Skip is up only while the game's cutscene state (`CutsceneContext.state`) is not 0, in both games
  (`patch/*/hud.toml`). At the title and the credits it is as before.
- A tap still counting ends when its button goes away (`app/src/touch_controls.cpp`).

`inputtest touch-skip` and `touch-skip-mm3d` warp to a place with an arrival cutscene, tap Skip every 0.2 s from its
start until well into play, and fail when a screen opens.
