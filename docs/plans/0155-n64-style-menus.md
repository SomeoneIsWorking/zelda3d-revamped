---
id: 0155
title: "The N64 games' pause menus as an option"
status: planned
created: 2026-12-30
---

# The N64 games' pause menus as an option

Asked for 2026-12-30: the pause menu of the N64 games as a choice, with no N64 ROM needed from the player. The user's own N64
dumps on the development PC are the reference to match; the pictures are drawn as SVGs or taken from the 3DS games' textures.

## Design
- The N64 games' form: four pages as the walls of a room that turns from one to the next (items, map, quest status,
  equipment in Ocarina; items, map, quest status, masks in Majora), over the stopped game.
- It is to look like the N64 menus, side by side with pictures of them running: page layout, colours, frames, cursor, titles,
  the turn's speed and its sounds where the 3DS game has them. Nothing taken out of an N64 dump goes into git or a package:
  frames and page backgrounds are our own SVGs, icons and models the 3DS games' own from the player's dump.
- The numbers come from the N64 decompilations (zeldaret/oot `src/overlays/misc/ovl_kaleido_scope`, zeldaret/mm
  `src/overlays/kaleido_scope/ovl_kaleido_scope`): the
  pages' corners and places in the room, the camera's way round, the frames a turn takes, the cursor's moves and colours.
  The pictures of the games running are the check. The decomps' extracted art is the N64 games' and is not used.
  Neither repository carries a licence file (looked 2026-12-30), so their code is read for how the menu behaves and not copied.
- What the 3DS games added (more item slots, the notebook, songs played from the list) needs a place on the four pages.
- It is a second look over the same pages and the same input, drawn by the patch's menu canvas, not a second menu.
- Order: after issue 0135, plan 0137 and their release. First pictures of the N64 menus as the reference, then one page turning into the next in the game, before the others are drawn.
