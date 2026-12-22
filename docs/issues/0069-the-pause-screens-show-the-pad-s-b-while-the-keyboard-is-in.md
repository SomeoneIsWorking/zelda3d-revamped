---
id: 0069
title: "The pause screens show the pad's B while the keyboard is in use"
status: resolved
symptom: "Return on the Gear screen shows a B glyph with the keyboard in use"
state_items: S012
tags: mm3d,menus,prompts
created: 2026-12-18
updated: 2026-12-22
---

# The pause screens show the pad's B while the keyboard is in use

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211142`.

The Gear screen's Return carries the red B though the play HUD beside it shows key caps.

## Cause and fix
The keyboard's copy of a menu texture is made from the cells that name a `key` in `sets/hud/`. MM3D's
Return, No, Cancel and the notebook's Set, Remove and Skip named none, so they kept the pad's glyph.
They now name the 3DS button they press, as the Map screen's do.

Checked: the installer's own drawing of the three sheets has the Backspace cap on Return, No and
Cancel, E on Set and Skip and 4 on Remove, each over the whole of the pad's glyph. Not yet seen in a
running game. The ocarina screen's notes are not keyed yet.
