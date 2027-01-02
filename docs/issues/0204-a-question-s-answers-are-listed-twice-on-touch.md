---
id: 0204
title: A question's answers are listed twice on touch
status: resolved
symptom: on a touch screen a text's answers stand in the text box and on the app's buttons beside it
tags: touch,text
created: 2027-01-02
updated: 2027-01-02
---

# A question's answers are listed twice on touch

The user, 2027-01-02: "Touch dialog UI is good for dialog options but the dialog options are listed twice now, both in the
touch UI and the dialog itself".

Both games lay a box of text out at once and then draw more of its letters as it is printed. On touch the patch has them
draw the letters before the first answer only, and hides the cursor (`patch/*/text_answer.cpp`). A pad or a key taken up while the
question waits brings both back.

In MM3D the cursor's blinking shows it again after it is hidden, so it is given no size instead. The hook lies between the
game's loading of its animations' step into `s0` and its use; with `s0` lost, the box never opened and the game waited for
it. The hook keeps it.

Seen on the PC: the shooting gallery's question in OoT3D, on touch, on a pad and back. The owl statue's in MM3D is in
`inputtest touch-ocarina-mm3d`, which also takes up a key at the question.
