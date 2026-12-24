---
id: 0113
title: "Android: the phone falls behind, so pictures come late and the sound breaks off"
status: investigating
symptom: "OoT3D a bit choppy in play on the phone, its sound choppy"
state_items: S018
tags: android,performance,oot3d
created: 2026-12-24
updated: 2026-12-24
---

# Android: the phone falls behind, so pictures come late and the sound breaks off

Reported 2026-12-24 from the phone (Honor VKJ-NX9, Adreno 722, 60 Hz) while playing OoT3D.

A first look, read from SurfaceFlinger's present times without touching the phone (11 seconds of whatever was on
the screen): 615 presents, 55.9 a second, p50 16.7 ms, p99 33.3 ms, longest 50 ms; 43 intervals were longer than
one refresh, about 235 a minute. The thermal status was light, the battery at 39 °C, the fastest CPU core at its
highest clock.

The sound was reported choppy the same evening. The core played it unstretched: whenever the game ran late the
sound ran dry, and the frame limiter gives up any time lost beyond 25 ms, so the gap stayed.

Where the time goes (simpleperf, CPU clock at 1000 Hz for 10 seconds of play, one run, whatever scene the player
was in): the game's thread was on a core 81% of the time, the Vulkan worker 6.5%, the sound's thread 8.4%
(Android's resampler), the present thread 2%. Of the game's thread at least 24% is translated code or unnamed,
10% memmove, 6% compare-and-swap, 5% SDL, 10% or so malloc and free. Callers are not known yet.

- The sound is stretched on Android now (`core_settings.cpp`), which hides short lateness. Not heard yet.
- To do: the thread's needless work (allocations, copies, the HUD laid out anew every frame), measured with
  callers first.

## Where the game thread's time went

Profile with callers, 10 s of OoT3D on the phone (Honor VKJ-NX9, 0.13.0 test package, one run, 9666
samples at 1000 Hz, the game thread alone, which was on the processor 97% of the time). Shares of
that thread:

| Share | What | Now |
|---|---|---|
| 22.6% | the in-between frames' saved pages (`StoreJournal`): a buffer allocated and freed for each page, which Android's allocator gives back to the system (`madvise` alone 8.4%), copied three times to swap | buffers kept, swapped in one pass, a flat page table (core 0a2ad08af) |
| 15.2% | the window's size, safe area and density asked of SDL for each touch button of each frame | asked once a frame (`Hud::update`) |
| about 4% | the touch buttons' pictures found by a text key made anew each frame | as it was |

With the first two in (same phone, OoT3D in play, another scene, one run each): the game thread is on
the processor 74% of the time instead of 97%. Pacing over 55.9 s: 3318 presents, p50 and p99 16.7 ms,
14 of two intervals (15 a minute, from about 235) and one of 400 ms, not explained. Left, in shares of
the thread now: framebuffers made and destroyed each frame 6.9%, the saved pages' swap 5.6%, the
achievements' conditions 4.0%.
