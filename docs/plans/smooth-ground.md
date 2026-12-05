---
id: 0032
title: Smooth ground where its faces join
status: planned
created: 2026-12-02
updated: 2026-12-05
---

# Smooth ground where its faces join

User, 2026-12-02 (Fedora), after the ground fade landed: "Maybe we call also smoothen the parts where
ground faces join so they don't look sudden angle shifts on the ground".

The remakes' floors are coarse triangles; where two meet at an angle (a slope's foot or top, a
mound) the ground shows a sudden fold. The faces are to be smoothed so the ground bends there.

## State (2026-12-02)

Built on branch `ground-smooth` (`tools/z3dmods/ground_smooth.py`): every opaque floor triangle
redrawn as a PN-triangle patch, 3 (else 2) pieces a side, from face-weighted corner normals; open
edges, folds over 60° and stair ramps stay straight; a room stays flat where its index room is
needed by a ground fade. Not on `main`, because the frames show:

- Link's boots sink a few units beside the Kokiri bank at (200, 330, -640): the drawn ground bends
  up to 15 units off the flat faces (95% under 8), and the collision stays flat.
- The bank's crease (a 31-34° fold) softens only a little at that size.

The model's own normals are tuned for lighting (up to 45° off the faces) and bulge the ground up
to 41 units; the patches must be shaped from the faces.

To land it, the collision under each smoothed floor takes the same patches (scene collision:
8192 vertices, 32768 triangles, the node budget `bgcheck.Use`), so feet and ground agree.
