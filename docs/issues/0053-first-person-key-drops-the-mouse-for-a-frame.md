---
id: 0053
title: OoT3D's first-person key frees the mouse for a frame before the aim takes it
status: resolved
symptom: pressing the first-person key in play logs mouse released and captured again
tags: app,mouse,oot3d
created: 2026-12-09
updated: 2026-12-22
---

# OoT3D's first-person key frees the mouse for a frame before the aim takes it

Seen 2026-12-09 (Fedora desktop) in `inputtest camera`'s log, the first-person key pressed inside
the Deku Tree:

    mouse stylus: camera took 800 by 400 counts
    mouse released
    mouse camera: stylus took 0 by 0 counts
    mouse captured
    mouse aim: camera took 0 by 0 counts

`MouseAim::update` (app/src/mouse_aim.cpp) found neither the aim nor the camera for one frame
(`link_.looks()` false or the patch's pad mode not Play), so the window left relative mouse mode
and came back 34 ms later. MM3D at South Clock Town's owl statue goes straight from the camera to
the aim.

## Fix
The window keeps the mouse until six shown frames have passed with neither job (`kHandover`,
`MouseAim::update`), so the gap between the camera and the aim no longer frees it. The count is of
shown frames because `update` runs several times in one. Why the game shows neither for those
frames was not traced.

Seen 2026-12-22 (`inputtest aim-fast` on the Ally): the first-person key goes from the camera to the
aim with no "mouse released", which the same run logged before.
