---
id: 0206
title: Ocarina's Items tab does not show the last items of a full inventory, and Biggoron's Sword is called the Giant's Knife
status: resolved
symptom: the Hover Boots are owned but nowhere on the Items tab; the third sword reads Giant's Knife
tags: oot3d,menus
created: 2027-01-02
updated: 2027-01-02
---

# Ocarina's Items tab does not show the last items of a full inventory

A player's report (RecompLauncher 250965, the reply of 2027-01-02): the Hover Boots, got last, could not be found, and the save
was feared lost. It was not: the item is in the file.

The game puts a new item on the first free one of its grid's twenty cells, and past those on the nodes of its four item buttons
(`ItemMenu_ApplyLayout`). Up to 22 items take a place. Our menus showed the twenty cells only, as our slots replace those buttons.

The third sword's message goes by the file: Biggoron's Sword, the Giant's Knife or the broken one (0x438964). Ours took the cell's
own item, whose message is the Giant's Knife's.

## Fix

- The Items tab, and the Nintendo 64 style's page, have six columns: every node of the game's. An item may be put on any of them
  whatever Link's age, as they are no buttons here (patch/oot3d/item_grid.cpp).
- The game takes items Link's age cannot use off the buttons' nodes when an area starts. With the grid full and two to move it
  swaps both with the same cell, so one item is left without a place and the Bombs have two. `mendItemLayout` gives each
  item its one place as the screen opens, in files already in that state too.
- The sword's name and words are chosen as the game does (`cellWords`, patch/oot3d/menu_state.cpp).

The game's own pause screens (`menu_layout=0`, hidden) keep five columns.

Tests: `inputtest whole-inventory` (a grown Link, every item, the boots put on a button and worn), `whole-inventory-room` (a young one).
