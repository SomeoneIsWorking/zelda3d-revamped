---
id: 0057
title: With no items the stick plays the cursor's sound but the cursor stays on the first cell
status: resolved
symptom: an empty Items tab: the stick ticks, the ring stays on cell 0
tags: oot3d,menus,input
created: 2026-12-16
updated: 2026-12-16
---

# With no items the stick plays the cursor's sound but the cursor stays on the first cell

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report that the stick still makes menu sounds with no items and the cursor does not move (`<user>/bug-reports/20261216-183351`).

Reproduced (run ls1, the inventory poked empty): ItemMenu's cursor column steps 0 to 1 and the sound plays, but gItemMenuCursorNode stays 0; the Items tab draws its ring from that node.

Fix: every menu reader takes the cursor from the game's own column and row (`itemCursorNode`, patch/oot3d/item_grid.cpp); the stale node is no longer read. Run mn7, the inventory empty: the stick moves the ring off the first cell.

Since: v0.8.3.
