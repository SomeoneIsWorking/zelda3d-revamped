---
id: 0088
title: "The scene with Zelda and many like it cannot be skipped"
status: investigating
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
games. Built; to be seen in the game. A person's ordinary talk holds Link another way and is not
skipped.
