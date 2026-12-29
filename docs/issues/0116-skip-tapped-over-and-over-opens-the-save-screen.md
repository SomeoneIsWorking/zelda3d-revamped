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

- In a loaded file Skip was up only while the game's cutscene state (`CutsceneContext.state`) is not 0, in both games; since issue 0133 it is up whenever Start skips what is on
  (`patch/*/hud.toml`). At the title and the credits it is as before.
- A tap still counting ends when its button goes away (`app/src/touch_controls.cpp`).

`inputtest touch-skip` and `touch-skip-mm3d` warp to a place whose arrival cutscene the file
has not seen (OoT3D: Zora's Domain, since 2026-12-26; Kakariko's was seen, and Skip was up there only because the HUD
was hidden), tap Skip about 12 times a
second from its first frame until play, and fail when Skip never comes up or a screen opens.

Not reproduced: on Fedora the build from before the fix passed them too (OoT3D five times, MM3D once). Its log shows Skip
up for 0.1 s after OoT3D's screen was already play's, in MM3D for 1.4 s. To be seen on the phone.
