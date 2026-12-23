---
id: 0100
title: "MM3D in French: the world map's words are drawn over the English ones"
status: resolved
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

## Cause and fix

The texture pack has no French copies, so `sets/hud/mm3d-usa-rev1.json` names English as French's `stand_in`, and
`stoodIn` (`app/setup/imaging/hud.cpp`) made the French picture from the pack's English one and the game's own small
ones, pixel by pixel: wherever a pixel of the small French word was the same as the English one's, the pack's English
letters stayed. The French copy is now taken around the pixels that differ too, three of the game's pixels far, which
covers a letter's outline and the gaps where two words cross. "Return" and "Retour" begin alike, in two fonts, so the
table names that word's boxes (`words`).

It was not only the map: the words under the HUD's buttons, "En tout temps" and the days, and file select's lines had
the same English edges. Seen clean 2026-12-23 in the eight French menu pictures as the setup makes them from the 4K
pack.

Seen in the game the same day (Ally, French, 3x): the map's area names and the sign Termina have nothing behind them.
