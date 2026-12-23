---
id: 0106
title: "OoT3D's Songs tab: the last of the keyboard's slots runs off the panel"
status: resolved
symptom: "with the keyboard in use the Songs tab's button 8 is cut at the panel's right edge"
state_items: S015
tags: oot3d,menus,keyboard
created: 2026-12-23
updated: 2026-12-23
---

# OoT3D's Songs tab: the last of the keyboard's slots runs off the panel

Seen 2026-12-23 in `inputtest menus-keys` (Ally): with the keyboard in use the slots are the keys 1 to 8 in one
row, and the Songs tab's right panel is narrower than that row, so 8 was cut.

Cause: OoT3D's menu always put the keyboard's slots in one row. MM3D's put them in two where one does not fit.

Fix: the rule is one function for both games (`menuKeyboardSlotPlace`, `patch/common/menu_frame.hpp`).
Seen after it (Ally): 1 to 4 over 5 to 8 on the Songs tab, one row on Items (`inputtest menus-keys`); MM3D's as before.
