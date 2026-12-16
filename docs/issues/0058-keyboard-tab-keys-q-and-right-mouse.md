---
id: 0058
title: The keyboard steps between tabs on Q and the right mouse button
status: resolved
symptom: the header's tab steps show Q and a mouse button
tags: oot3d,menus,input,keyboard
created: 2026-12-16
updated: 2026-12-16
---

# The keyboard steps between tabs on Q and the right mouse button

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report questioning Q and the right mouse button for the tabs (`<user>/bug-reports/20261216-183416`).

In the play layout L is the target verb (Q) and R the shield (the right mouse button); the header's L and R glyphs are the message sheet's, keyed to those verbs.

Fix: the menus have a keyboard table of their own (app/src/pad_input.cpp `kPauseKeys`, the `pause` lines of `z3d --keys`): Q and E step the tabs, Space confirms, Backspace or Tab goes back, Enter saves, X is the second action. The mouse gives no button there, only the stylus. The header's L and R and the footer's A and X are drawn from new prompt-sheet cells keyed to those keys. Input test `menus-keys`: E steps to Gear and Q back.

Since: v0.8.3.
