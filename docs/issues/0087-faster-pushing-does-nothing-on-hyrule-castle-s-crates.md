---
id: 0087
title: "Faster pushing does nothing on Hyrule Castle's crates"
status: resolved
symptom: "the crates by the moat move at the game's own speed"
state_items: S006
tags: oot3d,push
created: 2026-12-18
updated: 2026-12-22
---

# Faster pushing does nothing on Hyrule Castle's crates

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-213139`.

Faster pushing was on. Suspected: these crates are another actor than Obj_Oshihiki, the only one the option covers (oot3d-faster-push-climb.md).

## Cause and fix
The crates are `Bg_Spot15_Rrbox`, an actor with its own push; the option covered `Obj_Oshihiki`
alone. `pushCrate` (`patch/oot3d/block_push.cpp`) now runs the crate's push step twice a tick and
shortens the pause after it.

Checked on the report's own state, with the crate's update run over its memory: one push of 20
units took 18 ticks and a pause of 15 (the report's behaviour); with the option on it takes 10 and
7 over the same 20 units, and with it off it is unchanged.

Seen 2026-12-22 (harness on the Ally, entrance 0x138, the crate at 950, -459 pushed west with the same
input): after four samples it is 60 units on with the option, 35 without, and Link stays on it.
