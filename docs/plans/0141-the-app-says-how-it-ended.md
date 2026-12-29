---
id: 0141
title: The app says how it ended, and offers a report after a crash
status: in-progress
created: 2026-12-29
---

# The app says how it ended, and offers a report after a crash

A crash leaves nothing a player or a maintainer can go by: the app's own log goes to standard error, the core's log is
written over at the next start, and neither says that the run ended badly (0138 was read from a line the graphics driver
happened to print). Asked for 2026-12-29.

- The app's log is a file too, `z3d.log` beside the core's `z3d_core.log`. A start keeps the last run's two as
  `*.last.log` (`app/src/run_mark.*`).
- `<user>/running.txt` marks a run in front. An orderly end empties it, and so do Android's background, where the system may
  end the app unasked, and a display that is closed with the app on it. A crash writes its signal (Windows: its exception)
  and the place into it (`app/src/crash_note_*`), a display server that refuses the window says so in it, and a run that
  was killed leaves it as it was.
- A start that finds one saves a report of the last run with its two logs under `bug-reports` and says where on the title
  screen until a game is played. Nothing is sent by itself. The tools' hidden runs leave no mark.
- Test: `inputtest ended` (a crash, a kill, an orderly end). Seen with the Windows package under Wine (a run
  ended from outside, its report and the notice). Left: a real Windows PC and the phone.
- macOS orders `stack_t`'s fields otherwise than Linux, so the first package build there failed on it (2026-12-29): they are
  set one by one.
