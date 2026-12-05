---
id: 0017
title: Unpaced input tests wait on the clock
status: open
created: 2026-12-03
updated: 2026-12-05
---

# Unpaced input tests wait on the clock

Found 2026-12-03 (Fedora desktop) while proving the Bombers' Notebook on the top screen.

`inputtest notebook-mm3d` never reached File 1: its shots show the opening, the attract mode's
title and PRESS START where the map, the notebook and play should be. `settings` stalled on File
1's page twice the same day and passed on a third run.

Cause: `tools/z3dmods/input_test.py` `_mm3d_file_1` (and `_oot3d_file_1`) press Start and A after
fixed `session.wait` seconds of wall time, while `UNPACED` runs these scenarios with the frame
limiter off, so the game is minutes further on by then (the attract mode has started). The
`UNPACED` rule (test-runs-audible.md) is that such scenarios wait on screens, not on time.

Fix: the boot to File 1 waits on what the app or the game reports (the title's PRESS START, file
select's list, play) through `session.expect`, as the menus' scenarios do, or the scenarios that
boot through the opening leave `UNPACED`.

2026-12-04 (Fedora desktop): `slots-mm3d` the same, twice: black at "play", the title at
"items-screen", then a "Save completed." box; it never reached File 1.
