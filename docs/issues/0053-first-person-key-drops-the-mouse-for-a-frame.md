---
id: 0053
title: OoT3D's first-person key frees the mouse for a frame before the aim takes it
status: investigating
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
The window now keeps the mouse until four frames have passed with neither job (`kHandover`,
`MouseAim::update`), so a frame between the camera and the aim no longer frees it. Why the game
shows neither for that frame was not traced.

Built, not yet seen in a running game.
