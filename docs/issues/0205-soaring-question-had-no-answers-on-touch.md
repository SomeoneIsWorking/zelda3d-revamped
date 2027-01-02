---
id: 0205
title: On touch the Song of Soaring's question had no answers, and taps chose the wrong statue
status: resolved
symptom: softlock on the soaring map on the phone; the question to soar shows no Yes or No
tags: mm3d,touch
created: 2027-01-02
updated: 2027-01-02
---

# On touch the Song of Soaring's question had no answers, and taps chose the wrong statue

The text box leaves its answers out on touch, where the app has them as buttons. The app drew no
buttons while a screen was up, and the soaring map is one: nothing could be answered. Android's Back
still closed it.

The game takes a touch's column by 1.25, from the touch screen's width to the top screen's map.
Here the stylus is read across the top screen already, so a tap chose a statue further right.

## Fix

- The app shows a question's buttons over a screen too, and tells the patch whether it would
  (`answer_buttons`, tools/z3dmods/slot_link.py). The text box leaves the answers out only then.
- The column is stretched once (patch/mm3d/map_screen.cpp `soarColumn`).
- A tap chooses a statue, and a tap on the chosen one asks (`soarTouched`).

Test: `inputtest touch-soaring-mm3d`.
