---
id: 0059
title: Backspace does not close the Items tab though the footer shows it for Close
status: resolved
symptom: keyboard Backspace does nothing on the Items tab
tags: oot3d,menus,input,keyboard
created: 2026-12-16
updated: 2026-12-16
---

# Backspace does not close the Items tab though the footer shows it for Close

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report that Backspace does not close the menu there (`<user>/bug-reports/20261216-183432`).

Backspace is the 3DS B only in the by-name table; the item screen reads the play layout, which has no Backspace.

Fix: Backspace is B in the menus' keyboard table (0058) and leaves an assigning screen (PadMode::Assign). Input test `menus-keys`: Backspace closes the Items tab.

Since: v0.8.3.
