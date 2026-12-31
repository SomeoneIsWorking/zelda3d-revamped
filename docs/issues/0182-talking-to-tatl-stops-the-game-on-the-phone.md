---
id: 0182
title: Talking to Tatl stops the game for a long time on the phone
status: investigating
symptom: "Majora's Mask on the phone: the game freezes when a text box opens, and may come back later"
state_items: [S018]
tags: app,android,frame-pacing,mm3d
created: 2027-01-01
updated: 2027-01-01
---

# Talking to Tatl stops the game for a long time on the phone

Seen on the phone with the test build of 2027-01-01.

**Cause.** A text box makes its panel in the middle of the game's drawing step. The in-between frames' panel tracker (`LayoutTrack`) read that panel
as it stood before the step, when its memory was still a freed block full of 0xDEDEDEDE: it took the filler for the panel's children, 256 at each
level, and every read of them wrote an error line. The core's log had grown to its 100 MB limit.

**Fix.** A panel whose parts are not in mapped memory, or that has more parts than any panel has, is left out of the in-between. The core gives zeros for
an unmapped page at a section's start and logs nothing.

**To do.** The same box before and after the fix, then on the phone.
