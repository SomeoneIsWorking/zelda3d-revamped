---
id: 0066
title: "A piece of START shows in the corner of the black boot screen"
status: resolved
symptom: "the top of the word START is drawn at the top left while MM3D boots to black"
tags: mm3d,title,screen
created: 2026-12-18
updated: 2026-12-22
---

# A piece of START shows in the corner of the black boot screen

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211017`.

At frame 94 after boot the screen is black but for the lower part of a glowing START in the top left corner (0 to 23% across, 0 to 4% down).

Root cause: `TitleScreen_Draw` runs before the screen's first update. `UiLayout_Calc`, which only the
update runs, had not worked the layout's matrices out: in the report's state every one is still the
identity, so PRESS START's parts are drawn centred on the screen's corner.

Fix: `drawTitlePressStart` (patch/mm3d/top_touch_screen.cpp) queues the layout only once its root has
been worked out at the place it is given. The update works it out every tick, so it is at most a
tick late. Seen in the game 2026-12-22 (harness on the Ally): black at frames 94 and 106.
