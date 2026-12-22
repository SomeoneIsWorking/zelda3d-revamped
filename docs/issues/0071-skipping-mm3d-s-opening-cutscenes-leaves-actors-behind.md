---
id: 0071
title: "Skipping MM3D's opening cutscenes leaves actors behind"
status: resolved
symptom: "after Start the Skull Kid stands or floats in play"
state_items: S010
tags: mm3d,cutscene-skip
created: 2026-12-18
updated: 2026-12-22
---

# Skipping MM3D's opening cutscenes leaves actors behind

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211215`, `<user>/bug-reports/20261218-211348`.

After the skip in the Lost Woods log the Skull Kid stands in front of a freely moving Link; after the next one the Skull Kid floats over the passage beside Deku Link.

Root cause: the skip stepped the cutscene interpreter to the script's end inside one tick, so the
actors never saw the cues between. In the first state `losthorse.jdb` has stopped at 600 as it
should, and the Skull Kid (actor 0x127) stands at (709, 0, -50), where its cues of frames 254 to 482
put it; the cue under which it leaves was never followed. The second is the same with `byemond.jdb`.

Fix: the skip runs the game's whole ticks, undrawn, until the script ends, instead of its interpreter
alone (docs/plans/cutscene-skip.md, "Whole ticks"). Checked against a model of the game: a walk
driven by speed ends where watching ends it. Seen in the game 2026-12-22 (harness on
the Ally): after both skips no Skull Kid stands in the woods or floats in the opening dungeon.
