---
id: 0054
title: The harness crashes or hangs on a hotswap or warp right after loadstate
status: open
symptom: patch:on, warp or respawn after loadstate of a bug report's state crashes or hangs the harness
tags: harness,tooling
created: 2026-12-15
updated: 2026-12-15
---

# The harness crashes or hangs on a hotswap or warp right after loadstate

Found 2026-12-15 on the Ally while checking the Deku Tree Start skip from the user's 2026-12-14
reports: after `loadstate:<report>/state.state` (restamped to the loading core's revision, issue
0047), `patch:on` crashed the harness, and `warp` or `respawn` hung it or crashed it. The skip was
checked instead on routes from boot (`ds-cmp`, `ds-pan-skip`, `ds-pan-watch`).

Expected: a state made with the patch on loads, and the patch or a warp works on from it, as from
a boot. Not yet looked into: whether the state's patch code and the hotswapped one disagree over
the patch's own memory, and what the hang waits on.
