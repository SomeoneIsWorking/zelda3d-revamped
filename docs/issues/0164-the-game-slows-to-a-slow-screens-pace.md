---
id: 0164
title: The game slows to the pace of a screen under 60 Hz, a Steam Deck's Gaming Mode among them
status: resolved
symptom: on a Steam Deck OLED Ocarina of Time 3D runs well in Desktop Mode, but in Gaming Mode it is slow and the sound crackles without end
state_items: S012
tags: [performance, pacing, sound, steam-deck, linux]
created: 2026-12-31
updated: 2026-12-31
---

# The game slows to the pace of a screen under 60 Hz

Reported 2026-12-30 by a player of v0.16.0 (RecompLauncher report 246418), with a log. Gamescope's Vulkan layer says in
it that the screen's refresh cycle is 20.00 ms: 50 Hz, which Gaming Mode sets by its own frame limit or refresh setting.

## Cause

The window's swapchain is FIFO in play, one image a refresh, and the core has as many frames as the swapchain has images (4 or 5).
At 59.83 images a second against 50 refreshes all of them are soon waiting, and the emulation then waited for one: it ran at
50 / 59.83 = 83% and the sound, made at the same pace, ran dry. Upstream asks SDL2 or macOS for the display's rate when the
window is made, which this build has not, and which a rate changed later, a compositor's frame limit or a hidden window
would not show either.

Reproduced in a headless Gamescope with its layer on: `z3dmods inputtest slow-screen` (50 Hz) read speed 0.835 with v0.16.1's core.

## Fix

Core db46c6cd4: with no frame free the oldest one waiting is left out instead of waited for, and for a second after that the window is given
only the newest, so the picture is not a full queue late. A screen that keeps up is never in that case, and shows every image as before.

Seen 2026-12-31: `slow-screen` (50 Hz) and `slow-screen-limit` (30 Hz) hold speed 1.000 where the first read 0.835; `interp` at 60 Hz shows
every image (no late one). Not seen on a Steam Deck itself, nor was the player's sound heard: the crackle follows from the speed.

## macOS

MoltenVK does not wait for the window's next picture where Vulkan says to (`vkAcquireNextImageKHR`) but inside the submission that draws
to it (`nextDrawable` under `vkQueueSubmit`). In v0.17.0 the present thread made that submission holding the renderer's submit lock, and the
worker's submissions waited for it (seen in the stacks on the Mac). Since core 3ab10f32d (v0.18.0) the copy to the window and its present
go to a queue of their own there, which takes no lock, and that wait is gone from the stacks.

The low speeds read on the Mac before (0.70 to 0.94, v0.16.0 to v0.17.0) were not the game's: macOS gave every program started from
that session late timers, a 14 ms wait ending about 90 ms late. Started as an interactive job, hidden, v0.17.0 and v0.18.0 both hold 1.000 in
Ocarina and v0.18.0 in Majora (2026-12-31). A screen that is slow itself has not been tried on macOS.
