---
id: 0061
title: B assigns an item on the Items tab but closes every other tab
status: resolved
symptom: pad B is item slot 1 on Items and Songs, Close elsewhere
tags: oot3d,menus,input
created: 2026-12-16
updated: 2026-12-16
---

# B assigns an item on the Items tab but closes every other tab

User, 2026-12-16 (Fedora, 3840x2160, OoT3D, single-screen menus): a bug report that B not closing on the Items tab is right for assigning but inconsistent with the other tabs; suggested: A takes the item, then a button assigns it, and B closes as everywhere (`<user>/bug-reports/20261216-183636`).

Items and Songs read the play layout so that any slot button assigns directly; the other tabs read the pad by name.

Fix: on Items and Songs, A takes the item or the learned song (prompts A Take, then "Press a button to assign it" with A Place or A Cancel); a slot button then assigns it, and B closes, as on every tab. B while something is taken puts it back. On Songs, X plays the song through its slot. Run mn7 (songs) and input test `menus-keys` (items).

Since: v0.8.3.
