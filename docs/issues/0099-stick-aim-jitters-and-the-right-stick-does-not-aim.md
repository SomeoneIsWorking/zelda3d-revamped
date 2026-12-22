---
id: 0099
title: "Aiming with a pad: the left stick jitters and the right stick does nothing"
status: investigating
symptom: "in first person or with an item aimed, the left stick turns the aim unevenly and the right stick not at all"
state_items: S012
tags: input,aim,interpolation
created: 2026-12-22
updated: 2026-12-22
---

# Aiming with a pad: the left stick jitters and the right stick does nothing

Reported 2026-12-22 from the last session on the Fedora desktop, played before the new picker; which game is not said.

- **Right stick:** docs/plans/pc-controls-hud.md's table gives it the aim in first person and with an item aimed. Only
  the mouse was built (`app/src/mouse_aim`, through the gyroscope): the pad's right stick goes to the C-stick, which
  neither game reads there.
- **Left stick:** the games' own aim (`Player_UpdateLook`, decomp docs/motion.md). The cause of the jitter is not
  known yet.
