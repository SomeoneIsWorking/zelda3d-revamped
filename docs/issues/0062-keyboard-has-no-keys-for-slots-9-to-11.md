---
id: 0062
title: The keyboard has keys for slots 1 to 8 only
status: resolved
symptom: slots 9 to 11 show pad glyphs and a 'pad only' hint on the keyboard
tags: oot3d,menus,input,keyboard
created: 2026-12-16
updated: 2026-12-16
---

# The keyboard has keys for slots 1 to 8 only

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report asking about the keys 1 to 8 followed by pad B, X and Y (`<user>/bug-reports/20261216-183736`).

app/src/pad_input.cpp kSlotKeys binds 1 to 8; the chord's slots (LB with B, X, Y) have no key.

Fix: the keyboard keeps slots 1 to 8, and the user chose to show only those on the keyboard (2026-12-16). The single-screen menus draw the keyboard's eight slots in one row, and the chord's four (with the LB+ badge) only while the pad is in use (patch/oot3d/pause_menu.cpp `slotsShown`). Input test `menus-keys`.

Since: v0.8.3.
