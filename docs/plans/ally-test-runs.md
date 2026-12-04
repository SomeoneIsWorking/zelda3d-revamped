# Test runs on the Ally

User, 2026-12-04 (Fedora desktop): find a way to run tests on the Ally. Earlier the same day a peer
session relayed the user's wish that heavy runs move to the Ally while Fedora measures another game.

## Design
`z3dmods run --harness` (and the runs built on it) can run on the second machine (`ssh ally`): the
build stays on Fedora; the app, its libraries, the installed mods and the game's files go to
`~/agents/z3d-mods/` there; the run's shots and log come back to the run's folder here.

## State
- 2026-12-04: not built.
