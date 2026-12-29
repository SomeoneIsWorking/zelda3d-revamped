---
id: 0133
title: "A chest's opening could not be skipped"
status: investigating
symptom: "Start does nothing while a chest opens; on touch there is no Skip button there"
state_items: S004, S012
tags: skip,touch,pad
created: 2026-12-25
updated: 2026-12-25
---

# A chest's opening could not be skipped

Reported 2026-12-25, from an earlier session with a controller.

## Found so far
- **Touch.** Since issue 0116 the Skip button was up only while a scripted cutscene ran, so a chest's opening, a door or
  a camera look had none, though Start skips them. Now the patch says in the link block whether Start skips what is on
  (`skippable`, `sceneSkippable` in both games), written as each update ends, and the button follows it.
- **Controller, OoT3D.** In play the app sends a pad's Start as the game's item screen button, D-pad Up. The One Screen
  takes the D-pad out of the pad once it has made its touch of it, so the skip, which reads the held buttons after the
  game's update, never saw it; the runs that proved the skip pressed the 3DS's START itself. Seen on the Deku Tree's
  map chest, 40 ticks after A: with START the installed game goes to the item's text, with Up it plays the whole opening
  (`chest-old-start`, `chest-old-up`). Without the base mod Up skips it (`chest-new-up`).
- **Controller, MM3D.** Start arrives as Select, and both Select and START skip South Clock Town's chest in the installed
  game (`chest-mm-select`, `chest-mm-start`).
- The D-pad's new use for the HUD's buttons (plan 0031 step 3) took Up out of the play input before the skip read it.
  Not released; Up is now left in while something can be skipped.

Open until a player has seen it with a controller and by touch in a release.
