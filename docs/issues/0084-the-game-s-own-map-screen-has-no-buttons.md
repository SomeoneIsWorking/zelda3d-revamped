---
id: 0084
title: "The game's own map screen has no buttons"
status: resolved
symptom: "with Game screens chosen, the map shows no tabs"
state_items: S001
tags: oot3d,menus,map
created: 2026-12-18
updated: 2026-12-22
---

# The game's own map screen has no buttons

Reported 2026-12-18 (Fedora, 2560x1540, OoT3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-212516`.

With "Pause menus" on Game screens the world map shows only a Backspace cap at the bottom left; the tabs to the other screens and the word BACK are missing. Suspected: hiding them for the single-screen Map tab (0060).

## Cause and fix
The game builds its map screen once. The Single screen option moves the map's tabs and BACK off the
screen at that moment, so they stayed away after the option was changed to Game screens. The quads
are now placed again when the option has changed while the map is up (`placeMapMenu`,
`patch/oot3d/pause_screens.cpp`).

Checked on the report's own state, with the patch's code run over its memory: the option reads Game
screens while the tabs and BACK stand at x 1000 and beyond; after `placeMapMenu` BACK is at -40 and
the tabs' frames at 90 and 106. Not yet seen in a running game.
