---
id: 0085
title: "A vine wall in Hyrule Castle's grounds has no ivy"
status: resolved
symptom: "one climbable vine is still a flat card with Ivy chosen"
state_items: S003
tags: oot3d,vines
created: 2026-12-18
updated: 2026-12-22
---

# A vine wall in Hyrule Castle's grounds has no ivy

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-212738`.

The marked vine hangs on a rock wall (39 to 64% across, 5 to 55% down); the vines at its edges are drawn as ivy or a card, to be told apart from the state. S003 claims every climbable wall in OoT3D.

## Cause

The wall is Hyrule Castle's grounds' first climb, at (-660, 1450 to 1606, 1560) in room 0, not the forest. Its vine is painted on an opaque sheet of the scene's rock, `s15_kabe_02`, which the set did not list; only the grounds' other vine, the card `s15_tuta_01`, was.

## Fix (2026-12-22)

`s15_kabe_02` is one of the set's vine `regions`, so ivy grows over the patch. Its painting under the ivy is the strip of `s15_kabe_01` that runs on between the walls on either side (u 0.125 to 0.375, the moss at the top and the grass at the foot): a `region_walls` entry can now name boxes of a sheet.

Checked from the game's files: the patch's 8 faces grow 1154 pieces, and the made sheet shows plain rock there. Every scene's climbable walls were matched with the textures drawn on them; no other unlisted one has painted vines.

Seen in the game 2026-12-22 (harness on the Ally): ivy covers the patch from the grass to the top, on plain rock.
