---
id: 0186
title: A dialog of its own for touch
status: in-progress
created: 2027-01-01
---

# A dialog of its own for touch

Asked for on 2027-01-01: with fingers, a text and its answers are shown by an interface made for them, not by the game's box, where an answer was
chosen with a stick that could not be seen. The pad and the keyboard keep the game's box.

- An answer is a button of a thumb's size with the game's own words for it. A tap gives it, through the game's own choice.
- The stick still moves the choice, and stands in its corner while a question is up. A tap on the right side gives the answer it is on.

## Progress

- The answers are buttons beside the game's box, with the words the game laid out (`TextLines`, `patch/common/text_answer.hpp`; `Hud::touchAnswers`).
- In Ocarina the rows' places in the box are not known by line, so there only the buttons take taps. The resting stick stays clear of a box at the foot.
- The text itself is still in the game's box.
