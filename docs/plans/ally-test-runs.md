---
id: 0019
title: Test runs on the Ally
status: done
created: 2026-12-04
updated: 2026-12-05
---

# Test runs on the Ally

User, 2026-12-04 (Fedora desktop): find a way to run the tests on the Ally. Earlier the same day a peer
session relayed the user's wish that heavy runs move to the Ally while Fedora measures another game.

## Design
`z3dmods run --harness` (and the runs built on it) can run on the second machine (`ssh ally`): the
build stays on Fedora; the app, its libraries, the installed mods and the game's files go to
`~/agents/zelda3d-revamped/` there; the run's shots and log come back to the run's folder here.

## State
- 2026-12-04: built (`z3dmods run ... --harness --host ally`, `tools/z3dmods/harness_host.py`).
  Shown on the Ally (`ally1`): MM3D boots, warps, opens the single-screen Items, Masks and Songs
  tabs and closes them; the shots and the log came back to `scratch/runs/ally1/`. The first run
  sent the textures (1.9 GB); later runs send only what changed.
