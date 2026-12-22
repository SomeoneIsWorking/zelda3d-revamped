---
id: 0081
title: "3D chains on the drawbridge"
status: done
created: 2026-12-18
---

# 3D chains on the drawbridge

Asked for 2026-12-18 (Fedora, OoT3D): `<user>/bug-reports/20261218-212332`.

The report asks for real 3D chains where the Market's drawbridge chains are flat, crossed cards.

## Design

The chain is one actor model (`actor/zelda_spot00_objects.zar`, `hanebashi01_chain_model.cmb`): an
iron eye and two flat strips, 45 degrees to either side, painted with links. At install
(`tools/z3dmods/chains.py`, the set's `chains`) each painted link becomes an iron one in its place,
every other one a quarter turn on, and the eye a round ring. The model keeps its shapes, materials
and texture, so the game moves and lights it as before and a texture pack still dresses it.

## Progress

- Built 2026-12-22: 32 links and the ring, 8,576 triangles; the archive grows from 26 KB to 177 KB.
  The report's state, taken at the bridge, has 4.6 MB free in one block for it.
- Drawn offline beside the game's own model: the links hang through each other and every face looks
  outward.
- Seen in the game 2026-12-22 (harness on the Ally), the bridge down, by day: from the road and from
  the bridge, both chains hang as linked iron from the rings to the wall, lit as the bridge is. Not watched: the bridge
  moving; the game moves the model whole, as it did its own.
