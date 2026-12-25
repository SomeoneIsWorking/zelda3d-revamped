---
id: 122
title: "The 3D vines are missing after Load state"
status: open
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

Also seen there, not looked into: a state saved with the harness's `savestate` in a hidden run is refused by the menu as saved
with another install of the game; one saved from the menu loads.
