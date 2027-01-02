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

patch/mm3d/mask_hair.cpp has the step and the placing of the bones. Each strand is two segments that
fall, trail and swing, held off the ground and out of the head. A real draw steps them once, and an
in-between lays each segment between the last two steps. Near a stray fairy they float and glitter,
as in the game.

