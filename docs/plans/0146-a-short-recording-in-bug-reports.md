---
id: 0146
title: A bug report carries a short recording of the last seconds
status: planned
created: 2026-12-29
---

# A bug report carries a short recording of the last seconds

Wanted in every project, 2026-12-29. After the open player reports.

- `lucent/clip_recorder.h` keeps the last 10 to 15 seconds, small pictures with their sound, on a thread of its own; the
  shared form (`bug-report` 39213cb or later) plays them and attaches them. Needs a Lucent of 2026-12-29 or later.
- The app feeds it each presented picture (`GameWindow`) and the core's sound, and gives it to `BugReportScreen`.
- The report after a crash (0141) has no recording: what is in memory goes with the app.
- Its cost is measured on the phone and the Ally, playing, in the units of `perf-units`; no picture is read back from the
  graphics card where that would hold up the game.
