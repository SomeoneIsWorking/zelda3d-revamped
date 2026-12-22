---
id: 0054
title: The harness crashes or hangs on a hotswap or warp right after loadstate
status: investigating
symptom: patch:on, warp or respawn after loadstate of a bug report's state crashes or hangs the harness
tags: harness,tooling
created: 2026-12-15
updated: 2026-12-22
---

# The harness crashes or hangs on a hotswap or warp right after loadstate

Found 2026-12-15 on the Ally while checking the Deku Tree Start skip from the user's 2026-12-14
reports: after `loadstate:<report>/state.state` (restamped to the loading core's revision, issue
0047), `patch:on` crashed the harness, and `warp` or `respawn` hung it or crashed it. The skip was
checked instead on routes from boot (`ds-cmp`, `ds-pan-skip`, `ds-pan-watch`).

Expected: a state made with the patch on loads, and the patch or a warp works on from it, as from
a boot.

Likely causes, read 2026-12-22 and not yet shown: a state holds the path of the dump it was made with, so
on another machine the core's file system asserts at the first load after it; and it holds the file
table of its set, so a set installed since answers its reads with the wrong bytes. A warp or respawn is
the first thing to load. Until fixed, a report's place is reached from a boot (`respawn`, `warp`).
