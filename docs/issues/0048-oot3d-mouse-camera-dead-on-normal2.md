---
id: 0048
title: OoT3D's mouse camera does nothing where the scene sets Camera_Normal2, and is not raw
status: resolved
symptom: the mouse does not turn the camera on Kokiri Forest's boardwalk by a house's trunk; elsewhere it feels sway-ish
tags: oot3d,camera,mouse
created: 2026-12-08
updated: 2026-12-08
---

# OoT3D's mouse camera does nothing where the scene sets Camera_Normal2, and is not raw

User, 2026-12-08 (Fedora, 2560x1552 window, OoT3D, Kokiri Forest at night, Link on the boardwalk
against a house's trunk): a bug report that the mouse camera does not work there and grass floats
in the air (`<user>/bug-reports/20261208-182559-mouse-camera-doesn-t-work-here-and-grass-in-air`), free_camera
On. The user, the same day: the mouse camera is not raw either; it sways.

The 2026-11-24 report of the mouse working only sometimes on Kokiri Forest's log walkway was closed
by 8f32b7c (the ledge pull-up's `Camera_Unique1`); this spot is another camera function.

## Reproduced

The report's state (loadable after 0047, through a copy with the loading core's revision), on the
harness with the report's install: a mouse move of 400 counts, accepted by the app as the camera's
(`mouse camera:` in the log), leaves `camDir` and the view at -159.944 degrees for 40 frames
(`scratch/lanes/openissues/runs/step1`).

## Cause

- `patch/oot3d/free_camera.cpp` `FreeCamera::follows` took `Camera_Normal1`, `Jump1` and `Unique1`
  as Link's follow camera. Kokiri Forest's camera data puts setting 0x12 on that boardwalk, and
  settings 0x12 and 0x13 run function 3, `Camera_Normal2`, in modes 0 and 13 (the whole table read
  from RAM, decomp/oot3d `docs/camera.md`). The orbit never engaged there, so the mouse's turn was
  taken and dropped.
- The same function gave up when `CStick::read` failed (ir:rst not opened), dropping the mouse
  with the stick.
- Raw: from the mouse to the tick nothing eases. `MouseAim::move` turns counts into binary angles,
  the slot link adds them up, and the orbit adds them to its yaw in the next `Play_Update`: a step
  of 200 counts turns the view 10.0 degrees in that tick, no tail. The in-between frame interpolation
  draws blended the eye on a straight line between the two ticks' eyes, which cuts the orbit's chord:
  turning, the eye came closer to Link on every in-between (by 1 - cos(turn / 2), 2% at 24 degrees a
  tick) and went back out on the tick.

## Fix

- `follows` takes `Camera_Normal2` (`CAM_FUNC_NORM2`, decomp 6374970), so every setting whose
  follow camera is `Normal2` turns with the mouse and the C-stick.
- The stick reads as centred when ir:rst cannot be opened; the mouse turns the orbit regardless.
- `CameraTrack::inputs` blends the eye about the blended at (`blendOrbit`, motion_blend.hpp): the
  offset turned the short way, its length blended.

Left as designed: the interpolation shows tick k - 1, the in-between, then tick k, so a tick's turn
shows half a frame later than it would without the in-between (docs/plans/replay-interpolation.md).

## Proof

`scratch/lanes/openissues/proof/mouse/`: `mouse-vs-yaw.png` (mouse turn asked against the camera's
yaw each frame: main flat at the report's spot; after, pulses of 200 counts step 10 degrees in one
tick with no tail, 20 counts a frame follows at 1 degree a frame and stops with the mouse), and
`after-clip.mp4`, the report's spot turned right and back with the mouse (the harness shows ticks
only), and `orbit-check.txt`, the shipping `blendOrbit` against the straight blend for a 24-degree
tick: the in-between eye stays 68.935 from the at where the straight one came to 67.557. The
windowed `inputtest interp-turn` with it: 299 replays, none refused, 598 in-betweens in 10 s.
