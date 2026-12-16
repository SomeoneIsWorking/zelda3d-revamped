---
id: 0055
title: On the pad, X closes the Items tab while its footer says B closes
status: resolved
symptom: pad X closes the Items tab; B assigns slot 1
tags: oot3d,menus,input
created: 2026-12-16
updated: 2026-12-16
---

# On the pad, X closes the Items tab while its footer says B closes

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report that the footer says B closes but X closes the menu (`<user>/bug-reports/20261216-183254`).

While the item screen is up the app reads the pad through the play layout (PadMode::Assign), so a slot button there assigns the cursor's item. X is the sword there, the 3DS B, which closes the screen; the pad's B is item slot 1, so it assigns instead of closing.

Fix: the single-screen menus read the pad by name while nothing is taken (a new slot-link mode, PadMode::Menu, patch/oot3d/slot_items.cpp): B is B and closes, X is X. Only once A has taken an item or song does the play layout come back, so a slot button assigns it (0061). Input test `menus-keys`: the pad's X leaves the menus open and B closes them.

Since: v0.8.3.
