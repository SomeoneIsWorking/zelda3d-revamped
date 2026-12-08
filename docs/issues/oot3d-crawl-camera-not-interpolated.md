---
id: oot3d-crawl-camera-not-interpolated
title: The camera while crawling runs at the logic rate
status: resolved
symptom: crawlspace view sways at 30 Hz with frame interpolation on
state_items: S002
tags: interpolation,camera,oot3d
created: 2026-12-03
updated: 2026-12-08
---
# The camera while crawling runs at the logic rate

User, 2026-12-03 (Fedora, 3840x2160, OoT3D, frame interpolation on): bug report on the crawling camera
looking low frame rate, not interpolated (`<user>/bug-reports/20261203-121148-crawling-camera-looks-low-fps-not-interpolated`).

Expected: the crawlspace camera moves in every in-between as the free camera does.

Reproduced 2026-12-05 in Kokiri Forest's crawlspace to the Kokiri Sword (harness state `crawl-a`:
`loadstate:kf teleport:-784,160,990 walk:-784,1045,1.5 hold:a,0.2 wait:1 stick:0,30000,1`; the
report's own state is from an older core and is refused). Crawling with interpolation on, the
presents changed by 35, 822, 34, 330, 35, 682 (mean absolute difference): each in-between nearly
equal to one neighbour (scratch/runs/crawl-on).

Cause: `Camera_Subj4` (0x25CD80, decomp/oot3d `docs/camera.md` "The crawlspace camera") does its
work only in `Gameplay_Draw`'s second camera update and adds 3000 to its sway phase
(`Camera.subj4Phase`, +0x30) on each run, so a replay, starting from the tick's state, swayed the
view by the newer tick's phase; the camera track blended only the eye and at, which the function
rebuilds from the phase and Link's position.

Fix: `app/src/camera_track` blends a draw phase (`camera_draw_phase` in
`patch/oot3d/interpolation.toml`) from the two ticks' samples while both run the named function,
and the replay's draw steps it once, landing it the fraction of the way to the next tick's, as
`Player.damageFlashTurn` is. The camera function lookup is now its own group of the table, shared
by the door cut and the draw phase. After it (scratch/runs/crawl-fix against crawl-off, the same
input): every present changes, by 769, 685, 536, 321, 37, 297, 528, 705, 768, where off changes on
every second (866, 0, 822, 0, 336, 0, ...); `crawl-fix/crawl-zoom-off-vs-on-2-8.png`, the
crawlspace's exit, off above. `interp leakcheck` crawling (crawl-leak): 58 replays, 0 refused,
0 leaking. The Fire Temple door run still gives 2 cuts and 2 refusals (door-cut, 163 replays).

Replaced 2026-12-08 by the general fix: every camera function that works in the draw's second
update (`View.updateCamera` set, decomp/oot3d `docs/camera.md` "The per-frame update"), not
only `Camera_Subj4`, is blended from what the two real draws showed. `camera_track` samples
such a tick's view and active camera from the memory the real section left
(`section_memory`'s `readEnd`), and the replay writes the flag clear, so its draw shows the
blend and runs no camera function again (`view_update_camera` in the table; the draw phase and
its table keys are gone). Crawling (scratch/runs/crawl-on2 against crawl-off2, the same input,
on the Ally): every present changes while Link crawls (8.79, 9.48, 8.76, 9.52, 8.88, 9.30 in the
crop) where off changes on every second (12.26, 0, 11.76, 0, ...),
`scratch/lanes/interp/crawl-on-vs-off-40-46.png`, off above; one hold where the camera turns from
the tunnel to behind Link as he enters (`crawl-cut-20-26.png`). `interp leakcheck` crawling
then turning in first person (cam-leak): 100 replays, 0 refused, 0 leaking.
