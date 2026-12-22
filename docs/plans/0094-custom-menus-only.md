---
id: 0094
title: "The custom pause menus are the only ones offered"
status: in-progress
created: 2026-12-22
---

# The custom pause menus are the only ones

Decided 2026-12-22: the player only wants our single-screen menus, so the games' own pause screens
are no longer offered in either game. Their code stays and keeps working: other players may ask
for them back.

## Design
- What "Single screen" shows is what everyone gets. The "Pause menus" option stays defined but
  marked as not offered: the options screen does not list it, and a value an older version stored
  is ignored. Taking the mark away brings the choice back.
- Before that, each thing they could do is found in ours, in both games, by pad, by
  keyboard and by mouse: assigning to every slot (the chord's too), equipping, songs, the map's
  floors and areas, saving, and what only a story moment opens (choosing where to soar, giving an
  item to someone, the ocarina's list).
- The look is checked on every tab against the plate, count and edge faults of 0093.

## Done when
Both games' pause screens are ours in the running product, the input tests cover them, and one short
test a game still runs the old ones.
