---
id: 122
title: "The 3D vines are missing after a second Load state in one process"
status: open
symptom: "the Deku Tree's vines are drawn after the first loaded state and not after later ones"
state_items: []
tags: oot3d,vegetation,savestate,debug-menu
created: 2026-12-25
updated: 2026-12-25
---

# The 3D vines are missing after a second Load state

Found 2026-12-25 on the Mac at f93e5e0 while 0119 was looked into, in hidden runs only: a state in the Deku Tree loaded several times in
the same process shows its vines the first time and not after later loads. Not looked at in a window, nor on Linux.
