---
id: 0013
title: Grass drawn in the air
status: resolved
symptom: grass blades float over Kokiri Forest's cliffs, decks and house trunks, some drawn over Link
tags: oot3d,grass,install
created: 2026-12-03
updated: 2026-12-08
---

# Grass drawn in the air

User, 2026-12-03 (Fedora, 3840x2160, OoT3D, Kokiri Forest by the Know-It-All house): bug report
on grass floating in the air (`<user>/bug-reports/20261203-121120-grass-in-air-d`). User, 2026-12-08 (Fedora,
Kokiri Forest at night, Link on the boardwalk by a house's trunk): bug report on the mouse camera not working
here and grass floating in the air (`<user>/bug-reports/20261208-182559-mouse-camera-doesn-t-work-here-and-grass-in-air`;
its camera half is 0048).

Observed: grass blades floating above the ground: tufts on the cliff face, and tall blades in front
of the trunk at Link's height, drawn over Link. Expected: every blade on the card it grows from.
Both reports' states reproduce it.

## Cause

`tools/z3dmods/grass.py` puts a room's blades in culled mesh entries of their own
(`Room.with_entries`), each with the sphere round its blades as the entry's centre and radius, and
the blades' positions in room coordinates. OoT3D draws an entry's model moved to the entry's centre
(the games' own one entry a room is centred at 0, so this never shows in the game). Kokiri Forest
room 0's grass entry is centred at (548, 157, -102), so all its 8656 blades drew 548 units along x,
157 up and 102 back from their cards.

Found on the 2026-12-08 state: not the lawn (no lawn was loaded in the harness and the blades stayed,
also with the patch off), not an actor, and no geometry of the room file stands there. Zeroing the
blades' positions in VRAM (`0x1F15A580`, byte-equal to the installed file) removed them; bisecting
the vertices put the blades at the trunk on a card at (60, -79, 990) by Saria's house, and a camera
fit to where single blades drew came out at the real camera less the entry's centre. Taking the
centre off every position in VRAM put them back on the ground. The centre is read when the room
loads: changing it in RAM changed nothing.

The same translation explains the Deku Tree's hanging stems that "the game skipped" under a sphere
round them (centre 5, 482, 85): they drew 482 units up (docs/plans/3d-vegetation.md, corrected).

## Fix

`grass._entries` stores each entry's model positions less the entry's centre (rounded to the
whole units the entry holds), so the game's move puts every blade back on its card. The vines'
entries keep centre 0 (`vines.EVERYWHERE`). The zsi and vines notes say what the centre does.

## Proof

`scratch/lanes/openissues/proof/grass/`: `report-before-after.png` (the 2026-12-08 state as reported,
and the same frame with the entry's positions centred in VRAM: the blades over the trunk and Link
are gone, the edge's grass stands on the ground), `bisect-house-off-vs-blades-off.png` (the house
taken out shows the blades standing in the air where it was; the blades taken out leave the trunk
clear), `kf-fresh-boot-before-after.png` (fresh boot, `warp:0xEE`, teleport to the report's spot,
before and after reinstalling with the fix: the blades floating over the cliff top are gone; runs
`openissues-grass-before3`, `openissues-grass-after3`).
