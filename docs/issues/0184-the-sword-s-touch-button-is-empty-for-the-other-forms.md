---
id: 0184
title: The sword's touch button is empty for Link's other forms
status: investigating
symptom: "As Deku Link with magic the bottom right touch button shows nothing, though it blows the bubble"
state_items: [S018]
tags: app,touch,mm3d
created: 2027-01-01
updated: 2027-01-01
---

# The sword's touch button is empty for Link's other forms

Asked for on 2027-01-01 after playing Deku Link on the phone.

**Cause.** The button shows the sword's picture, which only human Link and the Fierce Deity have.

**Fix.** Deku Link's shows a bubble once he has magic (the game has no picture of one, so it is painted as the other marks are), Goron and Zora Link's the
game's word for a punch. The game sets a word of its own for the bubble
(41, `DO_ACTION_BUBBLE`, Shoot), which the app did not find on its sheet until 0198; the first version took any word for one that shows, and the button stayed empty.

Seen with touch as Deku Link with magic (`bubble-mm3d`, 2027-01-01). To be seen on the phone.
