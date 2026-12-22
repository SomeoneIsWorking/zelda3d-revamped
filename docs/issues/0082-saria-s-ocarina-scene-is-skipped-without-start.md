---
id: 0082
title: "Saria's ocarina scene is skipped without Start"
status: resolved
symptom: "the scene on the bridge ends at once by itself"
state_items: S010
tags: oot3d,cutscene-skip
created: 2026-12-18
updated: 2026-12-22
---

# Saria's ocarina scene is skipped without Start

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-212351`.

No Start was pressed when Saria gives the Fairy Ocarina, yet the scene ended as soon as it began. (The picture is of the Market, taken later.)

## Cause and fix
The skip keeps a latch from the press of Start until its cutscene ends. A cutscene that ended
without passing through the skip's own end left the latch set, and the next cutscene then ended on
its first tick with no press. The latch is now released on a scene transition, and after 8 play
ticks with no cutscene running (`patch/common/cutscene_skip.hpp`, `tick()`); a script chained within
those ticks still ends with the one skipped.

Checked outside the game:
- The state of another report of the same evening (20261218-213139) holds the latch set in free play.
- A simulation of the latch: the next scene lasted 1 of 200 ticks before, 200 of 200 after; a
  script chained 3 ticks later still ends at once.

This report's own state, saved after the scene, has the latch clear, so that this was the cause of
the report fits but is not proven.

Seen 2026-12-22 (harness on the Ally, the bridge's scene set unseen): Kakariko's intro skipped with
Start, then onto the bridge with nothing pressed: Saria's scene (entrance 0x5E0) plays on, and
waits at its first text for the player.
