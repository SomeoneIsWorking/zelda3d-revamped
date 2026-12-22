---
id: 0090
title: "The HUD is drawn over a text box"
status: resolved
symptom: "the buttons cover the end of a line when the text box is at the top of the screen"
state_items: S015
tags: mm3d,oot3d,hud,text
created: 2026-12-22
updated: 2026-12-22
---

# The HUD is drawn over a text box

Found 2026-12-22 in Tatl's talk on the opening dungeon's Deku Flower (harness on the Ally, issue 0075): the
game puts the box at the top of the screen when Link stands low in the picture, and our buttons lie
over the end of its lines. The 3DS game has its buttons on the touch screen, so nothing of its own
gives way.

Fix: the patch says when a text box is up (`text_up` in the link block, `tools/z3dmods/slot_link.py`),
in both games, and the app's HUD then keeps only its counters, in the bottom left corner.

Seen in the game 2026-12-22 (harness on the Ally): Tatl's lines are clear of the HUD from the first to her
question. OoT3D's guard in Kakariko talks with no HUD up, which returns when he is done; its HUD went
with the game's own there already.
