---
id: 0083
title: "The item counts on the Items tab are unreadable"
status: resolved
symptom: "white block digits cover the item icons"
state_items: S001
tags: oot3d,menus
created: 2026-12-18
updated: 2026-12-22
---

# The item counts on the Items tab are unreadable

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-212453`.

Single-screen menus, Items tab: the counts on the cells (5, 14, 5) and on the large icon are wide white blocks with a black edge, unlike the menu's type.

## Cause and fix
The counts were the game's own count digits (`HudCount`), made for its icons on a dark ground, drawn over
our paper cells. A cell's count is now in the menu's type on a small plate at the cell's corner
(`drawCellCount`, `patch/oot3d/menu_tabs.cpp`; the plates in `menu_atlas.py`), and the large icon has
none: "Carried: 5 / 10" beside it says it.

Checked: the patch builds, and the atlas's plates and digits, laid out as the patch does, are
legible for one and two digits. Seen in the game 2026-12-22 (harness on the
Ally) with 5, 15 and 8 on the cells.
