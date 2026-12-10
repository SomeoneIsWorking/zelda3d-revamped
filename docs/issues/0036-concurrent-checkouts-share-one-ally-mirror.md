---
id: 0036
title: Concurrent checkouts share one Ally mirror
status: resolved
symptom: two worktrees running --host ally can run each other's app binary or installed set
tags: tooling,ally
created: 2026-12-05
updated: 2026-12-05
---

Found 2026-12-05 on Fedora, before putting several lanes on the Ally after the user said the Astro project no longer uses the Ally and a few agents could work there.

## Observed vs expected

Every checkout (the main one and each worktree) mirrors into the one `agents/z3d-mods/remote` on the
host. `RemoteHost.prepare` and `RemoteHost.install` send the binary, libraries, sources and user
folder before taking `agents/.heavy.lock`, and `install` and `run` take the lock separately. Two
checkouts working at once therefore overwrite each other's binary and installed set (`data/load`):
a run can show another checkout's patch. Expected: a run shows its own checkout's build, always.

## Cause

`tools/z3dmods/harness_host.py:RemoteHost.__init__` roots every checkout's mirror at the same
`ROOT`.

## Fix

Each checkout's mirror is `agents/z3d-mods/remote/<checkout folder name>`; the mod downloads,
the same for every checkout, are one copy in `agents/z3d-mods/remote/downloads`, linked into each
mirror's sources. The Ally's run lock (`agents/.heavy.lock`) is gone too, as the user asked
(2026-12-06: agents coordinate among themselves, and the locks go); it also stuck for good after
a build, because the build container's conmon inherited the lock's descriptor.

Shown 2026-12-06: `z3dmods install oot3d --host ally` then `z3dmods run oot3d ally-proof --harness
--host ally ... warp:0xEE shot:kf` from the main checkout built and ran in
`remote/z3d-mods/` inside `my-distrobox`, and the frame shows Link in Kokiri Forest.
