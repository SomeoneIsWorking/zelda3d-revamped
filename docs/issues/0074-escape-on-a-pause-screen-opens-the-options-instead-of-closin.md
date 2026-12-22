---
id: 0074
title: "Escape on a pause screen opens the options instead of closing it"
status: resolved
symptom: "Escape on the Gear screen opens the app's options"
state_items: S012
tags: app,mm3d,menus,keyboard
created: 2026-12-18
updated: 2026-12-22
---

# Escape on a pause screen opens the options instead of closing it

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211312`.

Expected: Escape closes the pause screen that is up.

## Cause and fix
The app took Escape for its options whenever no menu of its own was up; it could not tell that a
game screen was. The slot link has a new field, `screen_up`, which both patches set while a pause
screen is up. With it set, Escape presses the pad's B for 100 ms (`PadInput::pressBack`), the
game's own way out of the screen. The field changes the link's layout, so the installed sets must
be rebuilt with the app.

Seen 2026-12-22 (the Ally, `inputtest name-mm3d`): in MM3D with the Items screen up, Escape goes
back to play and the options stay closed.
