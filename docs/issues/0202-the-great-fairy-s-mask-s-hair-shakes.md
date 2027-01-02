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

patch/mm3d/hair_swing.hpp is the motion: each segment keeps its own way in the world and is drawn on a
spring to where it hangs, behind Link and down. So the strands lag as he turns, come after him together,
and lie back in the wind as he runs. Limits keep them from the head, the face and the ground. Near a stray
fairy they float and glitter, as in the game.

patch/mm3d/mask_hair.cpp moves them after the game's update (`moveMaskHair`), and a draw only places the
bones, from the matrix of that very picture. An in-between lays each segment between the last two ticks.

A head that tumbles takes the hair over with it (a roll, 2027-01-02): the more its up turns in a tick, the more the strands hang from
the head's own back and not from the way he faces, and the harder they are drawn. Both halves of a strand stay over the ground.

## What was wrong before (all 2027-01-02)

- Angle limits about the head moved the strands with its every turn.
- Two free weights a strand, with no knowledge of the way he faces: strands froze upright or in front of
  him, each for itself. The game's own hang together behind him, and that is what ours is held against.
- The hair was stepped in the draw. An in-between is drawn before its tick's own draw, so it blended the two
  ticks before, and every second picture had the hair out of place, standing too. Measured on the PC,
  the mean change of the hair's speed a picture, sideways and up, running: 0.50 and 1.99 pixels before,
  0.44 and 0.38 after.
