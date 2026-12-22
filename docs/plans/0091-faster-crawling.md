---
id: 0091
title: "Faster crawling"
status: planned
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

Not started.
