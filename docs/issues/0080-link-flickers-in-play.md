---
id: 0080
title: "Link flickers in play"
status: investigating
symptom: "Link, or the picture, flickers in Hyrule Field and Hyrule Castle's grounds"
state_items: S002, S009
tags: oot3d,interpolation,flicker
created: 2026-12-18
updated: 2026-12-22
---

# Link flickers in play

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-212134`, `<user>/bug-reports/20261218-212307`, `<user>/bug-reports/20261218-213046`.

Seen at the top of Hyrule Field at night, more often outside the drawbridge by day, and badly in Hyrule Castle's grounds by the moat. Frame interpolation was on. A still picture cannot show it. Not known: whether interpolation is the cause.

## Ruled out by reading (2026-12-22)

- Pacing: with a tick of three or more vblanks the renderer holds the in-between until the next frame's buffer shows (`RasterizerVulkan::TakeInBetween`), so a heavy scene never steps back to the older frame.
- The logs' unmapped reads at PC 0x3FD27C (values such as 1.0 and ARM opcodes taken as addresses): the material track reads an animation as it stood at the section's start, before the draw made its model. Such a sample pairs with nothing, so it reaches no picture.

## Next

On the Ally: load each report's state, record consecutive presents with interpolation on and off, and compare Link's crop. All three states are in heavy scenes, and the model heap ran out in the same session (0089), so check first whether it is still seen with the larger heap.
