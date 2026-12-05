---
id: 0002
title: The app exits at start on a set an older package made
status: resolved
created: 2026-12-03
updated: 2026-12-05
---

# The app exits at start on a set an older package made

Painted Wall session for the user, 2026-12-03 (Ally, 12:50 UTC): z3d "closed before it showed a
window", logging "z3d-options.json: an option wants id, label, category and default". The Ally's
user folder held the OoT3D set from 2026-11-14, whose manifest has no option categories; the
package installed at 15:16 local reads categories.

Cause: app/src/main.cpp loadAll read every game's manifest at start, before SetInstall marked
the set outdated and the picker could make it again.

Fixed: the picker reads a manifest only for a set that is ready, and reads it again after setup
(docs/app.md). Shown: the package's picker on a copy of the Ally's user folder, in a headless
Gamescope, stays up on Ocarina of Time 3D with the set outdated (scratch/stale-set).
