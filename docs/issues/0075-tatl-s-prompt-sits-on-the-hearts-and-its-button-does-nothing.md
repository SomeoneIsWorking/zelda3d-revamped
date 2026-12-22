---
id: 0075
title: "Tatl's prompt sits on the hearts and its button does nothing"
status: resolved
symptom: "a D-pad cross, a red dot and \"Tatl\" over the hearts; the D-pad does not call Tatl"
state_items: S015
tags: mm3d,hud,input
created: 2026-12-18
updated: 2026-12-22
---

# Tatl's prompt sits on the hearts and its button does nothing

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211414`.

The game's Tatl prompt is drawn at the top left over our hearts, and with the D-pad as item slots no key or button is known that answers it.

## Cause

The game answers Tatl on the D-pad's Right and nothing else (decomp/mm3d `docs/hud.md`, "Tatl's
call"), and in play the app keeps the D-pad for item slots, so the press never reached it. The
prompt is a widget of the game's top screen HUD (`PlayHud.chatAlert`), which nothing hid. The
report's saved state has her call up (`PlayState.tatlCalling` 0x2A).

## Fix

- The look button (R3, F) answers her while she calls, as it does Navi in OoT3D
  (`patch/mm3d/tatl_call.cpp`); in first person and the pictograph box's view it still leaves the
  view.
- The game's prompt is hidden (`base_hud.cpp`), and our HUD shows its fairy, in the prompt's colour,
  in the eye's place with the button's glyph (`hud.toml`).
- Her message that says which button to press shows the look button (`sets/hud/mm3d-usa-rev1.json`).

On the report's state the HUD's conditions pick the red fairy, and on one without a call the eye.

Seen in the game 2026-12-22 (harness on the Ally), on the opening dungeon's Deku Flower: the red fairy is
in the eye's place, nothing lies over the hearts, and the look button opens her talk, whose text names
that button.
