---
id: 0177
title: Ocarina's fire, ice and light arrows could not be chosen
status: resolved
symptom: "in OoT3D's item menu the magic arrows are nowhere to be seen, so the Bow only ever shoots plain ones"
state_items: [S001]
tags: oot3d,menus
created: 2026-12-31
updated: 2026-12-31
---

# Ocarina's fire, ice and light arrows could not be chosen

Reported from Windows with v0.19.0 and the Tabs menu.

**Cause.** The game keeps the magic arrows off its item grid on purpose: they are chosen at the Bow, by taking it and putting it down on itself
(decomp `docs/item_buttons.md`, "The Bow's arrows"). That choice is a state of the game's own item screen, drawn on its touch screen. Our menus
drive the item screen but draw their own picture, so the choice opened with nothing shown.

**Fix.** Both menu styles choose the arrows themselves (`patch/oot3d/bow_arrows.cpp`): X on the Bow goes to the next owned kind, and the Tabs
menu also has a row of the arrows, which a click or a tap picks from. The choice is written as the game writes it. The game's own hidden choice is
passed over, so choosing the Bow twice puts it back.

**Seen** (input test on Linux, an adult's save with all three arrows): X goes round the four kinds in both styles, a click picks from the row, the
name, picture and count follow, and a fire arrow shot in play burns, costs one arrow and takes magic. Not looked at: French and Spanish, a tap on a
touch screen.
