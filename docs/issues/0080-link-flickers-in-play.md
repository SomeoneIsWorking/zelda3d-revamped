---
id: 0080
title: "Link flickers in play"
status: resolved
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

## Cause

Seen 2026-12-22 (harness on the Ally) where report 212307 was made, by the drawbridge by day, 180 presents walking
and turning: with interpolation on, single in-betweens draw Link dark (presents 9, 123 and 125) or the
world with a red cast (145), the presents either side right; with it off, none.

The light track (`app/src/light_track.cpp`) blended every light of the play state's list as a point
light, its first 12 bytes as three floats. The list's last two are the scene's directional lights, the sun and
moon, which keep a signed byte direction and their colour in those bytes. The clock moves them by a unit
every few ticks, and at each such tick the in-between lit everything by the bytes of a blended float.

## Fix

A directional light has a blend of its own, its direction and colour by the byte
(`light_directional`, `light_direction` and `light_directional_color` in `patch/oot3d/interpolation.toml`).

The same run with it (harness on the Ally): Link is lit alike in all 180 presents, and the frames that differ
most from both neighbours are the trees sweeping past the picture's edge. The other two reports'
places, the field at night and the castle's moat, are as clean.
