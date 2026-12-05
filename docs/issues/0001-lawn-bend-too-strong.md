---
id: 1
title: lawn bend too strong
status: open
symptom: grass under Link flattens like a tank rolled over it
state_items: S007
tags: lawn,render
created: 2026-12-05
updated: 2026-12-05
---

User, 2026-12-05 (Fedora, OoT3D): the grass now reacts to the character walking through it, as asked, but the effect is far too strong for a child's steps.

The bending is docs/plans/3d-vegetation.md "Cover the grass, sway, and bend underfoot": the patch's footstep trail (patch/oot3d/lawn_grass.cpp) and the host lawn pass (video_core/lawn.h, lawn_host).
