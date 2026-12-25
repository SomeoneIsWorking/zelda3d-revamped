---
id: 122
title: "The 3D vines are missing after Load state"
status: resolved
symptom: "the Deku Tree's 3D vines are not drawn after a loaded state"
state_items: []
tags: oot3d,vegetation,savestate,debug-menu
created: 2026-12-25
updated: 2026-12-25
---

# The 3D vines are missing after Load state

Found 2026-12-25 on the Mac at f93e5e0 while 0119 was looked into, in hidden runs only: a state in the Deku Tree loaded several times in
the same process shows its vines the first time and not after later loads. Not looked at in a window, nor on Linux.

2026-12-25, the Mac at 78f570c, hidden: the ivy is gone after the first load already, of a state an earlier run of the same build
had saved; the wall's bare painted vines show, and the hanging ivy is gone too. So it is the state coming from another process, or
the load itself, not the number of loads.

The same on Linux, from the first load on (`warp:0x0`, `savestate`, `loadstate`).

## Cause

Loading a state makes the core's renderer anew. `LawnHost` hands the renderer the scene's grass and ivy when the scene, the
marker or the table changes, and a state of the same scene changes none of them, so the new renderer had neither. A state
loaded from another scene showed them, which is why it looked like the second load's fault.

## Fix

The emulator counts its loads, and `LawnHost` shows everything again after one. Seen in the Deku Tree: the ivy and the hanging
stems after two loads; `inputtest debug` waits for Lake Hylia's grass after its Load state.

A state saved with the harness's `savestate` is refused by the menu as saved with another install of the game: the menu keeps a note of
the install beside its own states, which the harness does not write. Only the tools meet it.
