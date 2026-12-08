---
id: 0050
title: File select's sky flashes after a file's fade
status: open
symptom: starting a file fades to black, then one tick shows the file select sky at full brightness, then black again before play
state_items: S001
tags: oot3d,fade,file-select
created: 2026-12-08
updated: 2026-12-08
---

# File select's sky flashes after a file's fade

Found 2026-12-08 by the pauseframe lane, recording every present of A on File 1's Start (Ally
harness, `interp:off` and `on`): after the page fades to black, two presents (one tick) show the
file select sky undimmed with nothing over it, then black until play. Present on main before the
pauseframe fix (`scratch/lanes/pauseframe/before-interp-off-file-sky-flash.png`, presents 67 and
68) and after it (`after-interp-on-file.png`). Not yet investigated: likely the tick where file
select ends and the sky (TouchScreen2D_Begin's pass) is drawn without the fade.
