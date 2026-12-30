---
id: 0163
title: The left mouse button should shoot whatever is aimed
status: resolved
symptom: with keyboard and mouse an aimed item is expected to fire on the left button; the item texts name only the slot keys for it
state_items: S012
tags: [input, mouse, aim, text, mm3d, oot3d]
created: 2026-12-30
updated: 2026-12-31
---

# The left mouse button should shoot whatever is aimed

Asked for 2026-12-30, on seeing the Hero's Bow's text say to press [1] - [8] to shoot.

## What it does now

- A weapon that aims, in hand and not aimed: the right button held aims it until let go; clicked, until the next click, so a
  touchpad needs no scheme of its own. While aiming the left button shoots, and the right button or Esc leaves the aim with the
  weapon in hand. Otherwise the right button is the shield and Esc the options.
- The texts of both games, in the three languages, say to take the item out with its slot, aim with the mouse (the pad's RS) and
  shoot with the left button (RT). The two pictures are icon codes of the app's own, from 0x40, so no console code is
  borrowed (docs/plans/0132).

## Found on the way

- The left button fired only in first person: `itemAimed` was read in the look alone. An item held ready while targeting now
  fires too, and an item lent by a minigame goes by the sword's button.
- Ocarina's boomerang is aimed for as long as its button is held, over the shoulder and with state bits of its own
  (`PLAYER_STATE1_BOOMERANG`), and is thrown as it is let go. The app holds the slot for the player, the left button lets it go,
  and a press that shot never goes on to draw the sword.
- A text's own pictures first stood half a picture low and right: a sprite's quad is placed by its middle (`sprite.qsp`), not 0, 0.
- 16 lines of the rewritten texts were wider than their boxes, some since 0160. Every changed line was measured in the games'
  fonts (`ltn16.qbf`, `ltn16.gzf`) against the widest untouched line of the same kind of box: 244 units beside an item's picture in
  Ocarina; 247 on Majora's Items page and 260 in its item boxes. They are divided anew.

Seen 2026-12-31 (`z3dmods inputtest`): `aim-right` and `aim-right-mm3d` (click, hold, Esc, the count falls by one a shot),
`fire-target`, `fire-target-mm3d`, `fire-hookshot-mm3d`, `fire-gallery` (the shooting gallery), `aim-boomerang`, `fire`; Ocarina's three
item messages and Majora's Items page in English, French and Spanish with the mouse's, a pad's and touch pictures.
Not seen: Ocarina's bow and hookshot, which only the adult has and which share the Slingshot's path.
