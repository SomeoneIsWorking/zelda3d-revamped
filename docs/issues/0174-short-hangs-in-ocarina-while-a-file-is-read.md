---
id: 0174
title: Ocarina of Time 3D hangs for a moment now and then in play
status: resolved
symptom: "OoT3D stops for 0.1 to 1.1 seconds in the middle of play, without a scene change, mostly in the first half hour"
state_items: []
tags: performance,pacing,interpolation
created: 2026-12-31
updated: 2026-12-31
---

# Ocarina of Time 3D hangs for a moment now and then in play

From a player on Windows (RecompLauncher 248438, v0.18.0): about 35 single hangs in 80 minutes.

**Cause.** The picture between two game ticks is made by running the game's draw code again, alone. When a thing the draw code needs
is still being read from the card, `FileRequest_Wait` (0x0031B9C0) sleeps in a loop until the file thread has it. No other thread runs in
a replay, so the loop went on to the replay's limit of 400 million ticks. On the Ally that was 1,014 ms of processor time once, as the item
menu opened: `an in-between took 1014 ms: 400000073 ticks, 375 pages, tick limit at 0031BA9C`.

**Fix.** In the core (`section_replay`): a replay that has slept 32 times waits for another thread and stops at once, and the limit is 20 million
ticks. That one in-between is left out; the game's own pictures go on.

The app's log now says when an in-between took 30 ms or more and why, and its pacing lines name the longest part of the longest picture, so
a report shows what a hang was.
