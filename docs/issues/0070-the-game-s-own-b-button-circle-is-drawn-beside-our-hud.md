---
id: 0070
title: "The game's own B button circle is drawn beside our HUD"
status: resolved
symptom: "a B circle sits at the bottom right in play as Deku Link"
state_items: S015
tags: mm3d,hud
created: 2026-12-18
updated: 2026-12-22
---

# The game's own B button circle is drawn beside our HUD

Reported 2026-12-18 (Fedora, 2560x1540, MM3D, v0.8.6 or its checkout): `<user>/bug-reports/20261218-211331`.

A circle with a red B is at the bottom right (78 to 100% across, 72 to 100% down) as Deku Link; the pictures of human Link lack it. Our HUD is to be the only one, with the keyboard's caps when it is in use. Also in 211348, 211414, 211522, 211544 and 211714.

## Cause and fix
The patch hid the game's A button only. The B button is a widget of its own, `PlayHud.bActionButton`;
hiding that widget does not hold: while an item is on B, `PlayHud_Update` shows it again every
frame. `base_hud.cpp` now keeps the button's icon layout, `PlayHud.bActionIcon`, below the screen. What the game shows on B besides its ring goes to our
sword button (`patch/mm3d/hud.toml`): the words of the masks that act (Explode, Dance, March), the nuts Deku
Link drops in flight, and what a minigame leaves of the item on B (decomp docs/hud.md "The B
button").

Seen in the same reports afterwards: as Deku Link our sword button still showed the human's sword.
The save keeps the Kokiri Sword on B in the human's, the Goron's and the Zora's rows alike, and we
read the human's. The sword now shows for the human and the Fierce Deity only (`value_when`).

Checked: the patch and the app build, and each value the HUD now reads resolves in the states of
211348, 211522 and 211714 (in all three the game's B is empty, as in their pictures).

Seen in the game 2026-12-22 (harness on the Ally), human and Deku Link in one run: no circle, the sword on
our button for the human and none for the Deku. Not seen: a mask's word, a minigame's count.
