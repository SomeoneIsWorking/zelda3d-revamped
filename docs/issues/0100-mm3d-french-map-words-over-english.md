---
id: 0100
title: "MM3D in French: the world map's words are drawn over the English ones"
status: open
symptom: "in French the map's area names and the sign Termina have the English words showing behind them"
state_items: S015
tags: mm3d,map,french,textures
created: 2026-12-23
updated: 2026-12-23
---

# MM3D in French: the world map's words are drawn over the English ones

Seen 2026-12-23 on the Ally (harness run `mm-fr`, French, 3x) on the Map tab: "Ville et plaine", "Termina" on the
sign, "Montagne", "Marais", and the "Retour" and "Zoomer" words each have the English word's edges behind them.
"Océan", "Ranch" and "Canyon" look clean. The game's own map screen draws the same textures, so it is not the tab's.

## Lead

The texture pack has no French copies, so `sets/hud/mm3d-usa-rev1.json` names English as French's `stand_in`, and
`stoodIn` (`app/setup/imaging/hud.cpp`) makes the French picture from the pack's English one and the game's two small
ones. Where the small French word leaves pixels like the English one's, the pack's English letters stay. Next: take
the whole box of a word that differs from the game's French texture, not the differing pixels alone.
