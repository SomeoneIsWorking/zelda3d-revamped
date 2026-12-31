---
id: 0180
title: Running by touch is hard to hold
status: investigating
symptom: "on the phone Link falls back to a walk at the slightest movement of the thumb; only the stick's very edge runs"
state_items: [S018]
tags: app,android,touch
created: 2027-01-01
updated: 2027-01-01
---

# Running by touch is hard to hold

Reported from the phone on 2027-01-01.

**Cause.** The push was full only at the stick's edge, and the stick's middle came along as soon as the thumb passed that edge. So the thumb was
never further out than exactly full, and each movement back, however small, was below it.

**Fix, not tried on the phone yet** (`app/src/touch_controls.cpp`). The push is full from 65 % of the stick's radius on, and the middle comes along
only from one and a half radii. A thumb out there can come back 44 points before Link slows. The knob is drawn no further out than before.
