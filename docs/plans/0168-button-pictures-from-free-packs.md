---
id: 0168
title: "Button pictures from freely licensed packs"
status: planned
created: 2026-12-31
---

# Button pictures from freely licensed packs

A rule for every port (2026-12-31; re-harness, `game-port-structure`, "Button pictures"): the button and key pictures are by default those
of a freely licensed pack drawn by people, Kenney's Input Prompts (CC0; port-assets' `kenney-xbox`, `kenney-playstation` and
`kenney-keyboard`, since c395965). It goes out with the first release after v0.19.0 that touches the menus or prompts.

## To build
- An option "Button art" under Controls, beside "Button icons" (plan 0137), which keeps choosing the kind of pad: "Kenney", the default,
  or "Outlined", the present pictures. It acts at once. The player's own copies (PC, Ally, phone) are set to "Outlined".
- The app's own prompts take the set at each draw. In the games' sheets each look needs its cells: Ocarina's has too few free ones for a
  second look, so the sheet is one a look, swapped by the app; Majora's are whole textures until plan 0132 gives it a sheet.
- A picture the sets lack is looked for first in the same pack, then in another of the same look; only one no pack has is
  drawn, in that pack's style, and marked as drawn here.
- Kenney is credited in the option, the README and the packages' licences.

## Sets at hand (port-assets 15b5ab9)
- Also `kenney-nintendo` and `kenney-steamdeck`; `kenney-keyboard` has nearly every key.
- A second pack, `zacksly-xbox`, `zacksly-playstation` and `zacksly-nintendo` (CC BY 3.0), could be a further choice. Its credit line in
  the README is required where it ships. It has no `dpad_horizontal`, `dpad_vertical` or plain stick.
- White pictures are faint on light menus: look at them on Majora's paper pages and the notebook before they ship.

Pictures in a game's own style, such as the name keyboards and the touch controls that match the HUD, stay as they are.

Example: Sparks of Hope's `docs/button-pictures.md`, `src/button_look.h`, `tools/draw_buttons.py`.
