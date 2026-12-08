---
id: 0047
title: The app's states never load, a bug report's included
status: resolved
symptom: loadstate of a bug report's state.state fails with "core refused the state"
tags: core,tooling,bug-report
created: 2026-12-08
updated: 2026-12-08
---

# The app's states never load, a bug report's included

Found 2026-12-08 (Fedora) by the openissues lane: the user's report
`20261208-182559-mouse-camera-doesn-t-work-here-and-grass-in-air` would not load on the harness
(`loadstate`: "core refused the state"), and the chest lane had met the same with the 2026-12-03
report. Expected: a report's state loads in a harness of the same core.

## Cause

The core's `CMakeModules/GenerateBuildInfo.cmake` asked git for the revision only when
`<source>/.git/objects` exists. A core built from a worktree of the fork (whose `.git` is a file:
`dddc66785-clang` was built from `azahar-vines`) recorded `GIT_REV` "UNKNOWN". `System::SaveStateBuffer`
(`src/core/savestate.cpp`) then hex-decoded "UNKNOWN" to a few bytes and copied 20, so the header's
revision was whatever followed in memory (the report's reads `009b3b41927f...`), and
`LoadStateBuffer`, which compares it with `g_scm_rev`, refused every state that core made, in
itself too.

## Fix

Fork 68cf619d7: the revision comes from `git rev-parse HEAD` wherever `.git` exists, file or folder,
and the header copies only the bytes the revision decodes to. `AZAHAR_REVISION` moves to it. States
made before it carry a revision no core matches; the lane loads the 2026-12-08 report's through a
copy with the header's revision set to the loading core's (`scratch/lanes/openissues/bin/restamp.py`),
valid because both cores are built from the same source.
