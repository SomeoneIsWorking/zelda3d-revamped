---
id: 0016
title: The tools' runs play sound
status: resolved
created: 2026-11-27
updated: 2026-12-23
---

# The tools' runs play sound

User, 2026-11-27 (Fedora): they can hear the test runs.

Input tests (gamescope) and the nested Wayland check run the app windowed, so the core plays
through cubeb on the user's speakers. A tool's run is silent.

User, 2026-11-27 (Fedora): test runs silent and at unbounded speed where applicable; they need not
wait for vsync.

## Fix
`Z3D_SILENT=1` (or `--hidden`) gives the core the null sink, and `Z3D_UNPACED=1` (or `--hidden`)
turns off the frame limiter, vsync and asynchronous texture loading. Input tests always set
`Z3D_SILENT`, and set `Z3D_UNPACED` for the scenarios in `input_test.UNPACED`, which wait on screens
rather than on time. The nested Wayland check sets `Z3D_SILENT`. The report scenario runs at about
270 frames a second.

## 2026-12-23: loud music from the Ally
User report, 2026-12-23 (Ally): the device played the game's music loudly while nobody was using it, and
was switched off because of it.

A script tried a copy of the installed app with a launch line written by hand. It set
`PULSE_SERVER=/dev/null` and `SDL_AUDIODRIVER=dummy`, which the core's output does not heed (cubeb falls
back from PulseAudio to ALSA), and not `Z3D_SILENT`.

`tools/z3dmods/silent_run.py` now owns what every run of a tool starts with, for the app and for standalone
Azahar (`run` without `--harness` played sound too), and `z3dmods trial` runs a packaged or installed
copy through it; AGENTS.md rules out launch lines written by hand. With `Z3D_SILENT=1` the core has its
null sink, which opens no device; the microphone is now the null one as well. The app has no rumble
code, in its own sources or in the core's part it links, and a tool's run opens no real gamepad.
