---
id: 0012
title: Kokiri Forest's people appear too late
status: resolved
symptom: Kokiri Forest's Kokiri and Mido are not drawn until about 1350 units ahead of the camera
tags: oot3d,actors,patch
created: 2026-12-03
updated: 2026-12-16
---

# Kokiri Forest's people appear too late

User, 2026-12-03 (Fedora, 3840x2160, OoT3D, Kokiri Forest by the Know-It-All house): a bug report
that these actors load or draw only close by, asking for them to be visible much earlier (`<user>/bug-reports/20261203-121024`).

Expected: the Kokiri and their kind drawn from as far as the scene is seen. Related: the earlier
wish for an actor distance mod (`<user>/bug-reports/20261127-124255`).

## Cause

The game draws, and runs, an actor only while its projected depth lies in its uncull zone
(`Actor.uncullZoneForward` + `uncullZoneScale`, 1000 + 350 for every NPC; the actor's flag 0x40
says it is inside). On a fresh boot to Kokiri Forest (`warp:0xEE`, state `kf-fresh`), Mido at depth
1705 and a Kokiri at depth 1639 were not drawn while those at 1116 and below were.

## Fix

`patch/oot3d/actor_reach.cpp`, run each tick before the game's update: every NPC's
`uncullZoneForward` is raised to 4000 (Kokiri Forest is about 3000 across), so they are drawn and
move from as far as the scene is seen. Enemies and props keep the game's zones; the user's wider wish
for an actor distance mod stays in `docs/ideas.md` for those.

## Proof

`scratch/lanes/openissues/proof/actors/`: `npcs-before.txt` against `npcs-after.txt`, the same
state with the installed patch written over it: Mido (0x16D, depth 1705) and the Kokiri at depth
1639 go from not drawn to drawn, the zone 1000 to 4000; the ones behind the camera or off to the side
stay undrawn. `view-before.png` and `view-after.png` are the frame they were read in (both far NPCs are
hidden by the terrain from that camera).

## Reopened, 2026-12-16

User, 2026-12-16 (Fedora, from a run's screenshot of Kokiri Forest by the training ground): a Kokiri
girl was missing from the pillar by the waterfall, and they doubted the far kids had been done.

The uncull zone was only half of it. In Kokiri Forest and the Lost Woods `EnKo_Update`
(0x1B5F14) fades each Kokiri's model to nothing while the player is farther than its
`appearDist` (+0x2BC, 400 for every Kokiri in Kokiri Forest), however far its uncull zone reaches
(decomp `z3Dactor.hpp` EnKo). `actor_reach.cpp` raises every En_Ko's `appearDist` to 4000 in those
two scenes as well. Run kids7 (all eight at 400, alpha 0 at about 1000 units) against kids8 (4000,
alpha 255, the girl drawn on the pillar from the same spot).

