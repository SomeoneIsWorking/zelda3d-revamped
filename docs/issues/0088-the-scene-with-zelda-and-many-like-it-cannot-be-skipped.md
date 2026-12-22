---
id: 0088
title: "The scene with Zelda and many like it cannot be skipped"
status: resolved
symptom: "Start does nothing in the castle courtyard's talk"
state_items: S010
tags: oot3d,cutscene-skip
created: 2026-12-18
updated: 2026-12-22
---

# The scene with Zelda and many like it cannot be skipped

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-213603`.

Zelda and Link in the courtyard with an empty text box up. The report says many other scenes are the same.

Root cause: these scenes are no cutscene scripts. In the report's state no script runs
(`csCtx.state` 0) and Zelda's actor holds Link (`csMode` 1, IN_CUTSCENE) and opens one text after
another. The cutscene skip never sees them, and the scene skip refused whenever a text was up.

Fix: Start at such a text reads on through the scene (docs/plans/scene-skip.md, "Texts"), in both
games. A scene may go from such texts to a script and back (Zelda's does): one press goes on with it,
the scene skip handing over to the cutscene skip. Seen in the game 2026-12-22 (harness on the Ally): one
Start at Zelda's "Who?!" runs on through her talk and the script to "Do you have it?", which waits for
the answer. A press before the first text opens stops at that text, as at any the scene gives. A person's ordinary talk holds Link another way and is not
skipped.
