---
id: 0202
title: The Great Fairy's Mask's hair shakes and is stiff
status: resolved
symptom: the hair of the Great Fairy's Mask vibrates as Link runs, and sticks straight back as he stands
tags: mm3d,interpolation
created: 2027-01-02
updated: 2027-01-02
---

# The Great Fairy's Mask's hair shakes and is stiff

The game steps the hair in Link's draw (0x213358, decomp/mm3d docs/player_draw.md), and an
in-between picture draws again from the tick before, so it stepped the hair once more from there
with a head halfway. The hair also has limits of 27 degrees about straight back.

## Fix

patch/mm3d/hair_swing.hpp is the motion: each strand is two weights that hang from the head, with their
weight, the air and Link's trunk, and no knowledge of the way he faces, so they trail in a run and
swing out as he circles. patch/mm3d/mask_hair.cpp steps them once a tick and places the bones, and an
in-between lays each segment between the last two steps. Near a stray fairy they float and glitter,
as in the game.

The first version of 2027-01-02 had angle limits about the head, which moved the strands with its every
turn: that was the rest of the shaking.

Two things kept strands swinging for good on the ground: a straightening that pushed the end and not
the joint, and pushes out of the trunk counted as speed. Neither may add any.
