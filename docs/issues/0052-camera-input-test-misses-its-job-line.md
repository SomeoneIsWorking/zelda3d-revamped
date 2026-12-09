---
id: 0052
title: The camera input tests wait for a job line the boot to File 1 has already read
status: resolved
symptom: inputtest camera stops with "the app did not log 'mouse camera:' within 30s"
tags: tooling,input-test,camera,mouse
created: 2026-12-09
updated: 2026-12-09
---

# The camera input tests wait for a job line the boot to File 1 has already read

Found 2026-12-09 (Fedora desktop): `inputtest camera` fails on main before and after the overrides
refactor (docs/plans/overrides-not-patches.md, Proof).

## Cause

A test, not the app. `tools/z3dmods/input_test.py` `_camera_turns` waited for `mouse camera:`
after the boot to File 1, but `_to_file_1` (cd19211) waits for `mouse captured`, which
`app/src/mouse_aim.cpp` `MouseAim::update` logs in the same frame right after the job line
(`mouse camera: stylus took 0 by 0 counts`, then `mouse captured`). `Session.expect` reads on from
the last line it matched, so the job line was already behind it. `_interp` had the same wait.

## Fix

`_camera_turns` checks what the camera does instead of when its job starts: each mouse move
changes the picture more than three times as much as a second with the mouse still after them
(`camera.txt` in the run folder), and the first-person key ends the camera's job with the app's
own count of its travel, which must be the travel the test sent (`camera took 800 by 400
counts`). `_interp` drops the wait; the boot already waited on play.

## Proof

Fedora, windowed: `camera` passes (picture changes 10.58, 14.28, 10.26, 10.75 against 0.78 still;
`mouse stylus: camera took 800 by 400 counts`), `camera-mm3d` passes (15.63, 15.99, 15.70, 15.72
against 0.60; `mouse aim: camera took 800 by 400 counts`), `oot3d` passes. The shots show the
Deku Tree's and South Clock Town's views turning with each move.
