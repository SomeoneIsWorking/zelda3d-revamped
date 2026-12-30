---
id: 0144
title: The name of a new file does not start with Link filled in
status: resolved
symptom: "name entry opens empty with Link as a grey heading, and OK is refused"
state_items: []
tags: app,name-entry
created: 2026-12-29
updated: 2026-12-29
---

# The name of a new file does not start with Link filled in

Asked for before, and again 2026-12-29 with a picture: the hero's name should be there to take with OK. The screen
(`app/src/keyboard_screen.cpp`) put the game's hint, Link, up as a heading and opened with an empty field.

Fix: the heading says Name, and it opens with Link in the field, in the colour of a
chosen thing; Lonk where a file is called Link already, and Lunk where one is called Lonk too (`app/src/offered_name.cpp`,
from the saves). OK takes it; the first letter typed replaces it, and
Delete empties the field.

(Both games ask on the app's screen since 0151, and the patch's own rule below is gone.) OoT3D's own keyboard always opened with Link. The same rule is now where it takes that name (`patch/oot3d/new_name.cpp`),
from the files file select holds, Master Quest's looked at apart (decomp/oot3d docs/file_select.md "The files, and a new
one's name"). Run with files changed in memory: Lonk beside a Link, Lunk beside both, Link beside a Linkle and
for the first Master Quest file.

Shown by: `inputtest mm3d` (taken as it is) and `inputtest name-mm3d` (typed over).
