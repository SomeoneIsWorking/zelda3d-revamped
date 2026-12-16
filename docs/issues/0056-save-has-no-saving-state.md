---
id: 0056
title: The menus' Save shows no Saving state, and Saved is hard to see
status: resolved
symptom: the footer's Save turns to Saved in the same ink, nothing while it writes
tags: oot3d,menus,save
created: 2026-12-16
updated: 2026-12-16
---

# The menus' Save shows no Saving state, and Saved is hard to see

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report that there is no Saving step and that Save and Saved are hard to tell apart; an indicator was suggested (`<user>/bug-reports/20261216-183315`).

The footer's Save prompt only swaps its word to Saved, in the same dark ink, for two seconds after the write; nothing shows while the write runs.

Fix: Save steps through Saving..., held at least half a second, then Saved, and both show white on the dark tab pill so they stand out from the idle Save (patch/oot3d/pause_menu.cpp `savePrompt`, `drawFooter`). Run mn1: Saving and Saved on the pill.

Since: v0.8.3.
