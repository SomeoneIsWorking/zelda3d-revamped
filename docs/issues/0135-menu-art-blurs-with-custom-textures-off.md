---
id: 0135
title: The single-screen menu's art blurs with custom textures off, and the game's page shows through
status: open
symptom: "with custom textures off the inventory's cells, counts and LB+ are smeared and the game's own item page is faintly visible behind them"
state_items: S012
tags: hud,menu,oot3d
created: 2026-12-26
updated: 2026-12-26
---

# The single-screen menu's art blurs with custom textures off

Seen 2026-12-26 on Fedora (`scratch/runs/prompts-0132/p2.png`, bottom row), OoT3D, any device.

The menu's atlas in the game's own files is a small stand-in; the sharp one is its custom texture. With custom textures
off the stand-in shows: counts cannot be read, the panel lets the game's page through. The prompts had the same fault
and are now drawn into the game's files at a size of their own (plan 0132); the menu's atlas wants the same.

Beside it, textures on or off: in the Items page's BUTTONS row the button caps cover the lower part of the items.
