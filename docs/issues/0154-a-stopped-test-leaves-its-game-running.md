---
id: 0154
title: A test that is stopped leaves its game running
status: resolved
symptom: hidden Gamescope and z3d processes run on for hours after an input test was cut off by a timeout or a full machine
state_items: []
tags: [tools, tests]
created: 2026-12-30
updated: 2026-12-30
---

# A test that is stopped leaves its game running

Two hidden games ran on for about six hours on 2026-12-30: `debug-mm3d`, cut by a `timeout`, and `name-oot3d`.

**Cause:** Gamescope is started in a session of its own, so that a test can end the whole group, and only `Session.__exit__`
ended it. A SIGTERM ends Python without leaving the `with`, and neither did a failure while the app was starting.

**Fix:** `z3dmods` takes SIGTERM as an ordinary exit; a start that fails cleans up after itself; and Gamescope is started with the
kernel's parent-death signal (`silent_run.GAMESCOPE`, `setpriv --pdeathsig`), which also covers a tool killed outright.
