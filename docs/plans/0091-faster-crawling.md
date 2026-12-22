---
id: 0091
title: "Faster crawling"
status: done
created: 2026-12-22
---

# Faster crawling

Asked for 2026-12-22 (OoT3D): a mod that makes Link crawl faster through crawlspaces, beside the faster
pushing and climbing we have ([oot3d-faster-push-climb.md](oot3d-faster-push-climb.md)).

## Design

- An option of its own ("Faster crawling") next to those two in Gameplay, on by default as they are.
- Link's movement and the crawl animation speed up together, so his hands and knees keep to the
  ground, and he stops at the same places: entering, leaving and turning back work as before.
- Kokiri Forest's crawlspace to the sword, and the way to Zelda's courtyard, are the places to
  check, with frame interpolation on (the crawl camera runs in the draw).

## Progress

- 2026-12-22: option "Faster crawling" (`faster_crawl`, on). `Player_Action_Crawl` is overridden
  (`crawlPlayer`, `patch/oot3d/climb_speed.cpp`): the game's, then Link's `xzSpeed` doubled. The
  way in and both ways out are animations that move him, doubled as the climbs' are
  (`updateSkelAnime`). The guest's side is in decomp/oot3d `docs/player.md`, "Crawling".
- Seen in Kokiri Forest's crawlspace (entrance 0xEE, harness on the Ally), option off then on with
  the same input: 1.86 a tick off, 3.72 on. With it on Link crawls through and stands on the far side,
  and backed out halfway he stands where he went in and can go in again.
- Not run: the way to Zelda's courtyard, which goes through the same two actions, and a look at the
  crawl camera's motion at the higher speed (its blending is unchanged).
