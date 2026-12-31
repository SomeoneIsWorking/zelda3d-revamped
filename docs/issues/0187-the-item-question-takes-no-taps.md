---
id: 0187
title: A tap on an item someone asks for gives the one under the cursor
status: investigating
symptom: "Majora's Choose an item: a tap on the Moon's Tear hands over the Deku Nuts, because the cursor is on them"
state_items: [S018]
tags: app,touch,mm3d
created: 2027-01-01
updated: 2027-01-01
---

# A tap on an item someone asks for gives the one under the cursor

Seen on the phone on 2027-01-01.

**Cause.** The text that asks is still up behind the grid, so the app took the screen for a text's: its left side was the stick, a tap was A. The
grid's own taps (`clickChoice`, `patch/mm3d/choice_menu.cpp`) never came.

**Fix.** While the choice has the screen no text is reported as up, and a finger is the pointer there as on the pause screens.

Seen on 2027-01-01: asked by the Moon's Tear's buyer, a tap on the tear moves the choice onto it. To be seen on the phone.
