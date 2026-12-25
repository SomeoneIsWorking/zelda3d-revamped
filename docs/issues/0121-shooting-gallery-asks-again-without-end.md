---
id: 121
title: "The shooting gallery cannot be left: its question after a round takes no Nope"
status: resolved
symptom: "after a round, 'Do you want to play a game?' stays on Yes whatever the left stick or W and S do"
state_items: []
tags: oot3d,aim,input,minigame
created: 2026-12-25
updated: 2026-12-25
---

# The shooting gallery cannot be left

Reported 2026-12-25 by a player of v0.11.1 on Windows (RecompLauncher report 230629): the Market's shooting gallery cannot be quit.
Reported the same day on GitHub too (issue 4), as a question after a round that cannot be answered with No.

## Cause

After a round with a shot fired, the game asks for another round while the view is still first person. The app centres the game's
circle pad in such a view, because it turns the look by both sticks itself (`MouseAim::update`, since v0.10.0, 0099), and did not
except a text box. So the left stick and the keyboard's movement keys could not leave "Yes", and every answer began a round that costs 20
rupees. Only the D-pad chose. The question before a round comes in the ordinary view and was fine.

## Fix

While a text box is up (`SlotLink::textUp`) the circle pad is the game's again. MM3D's town gallery asks once the view has
left first person and never had this; its swamp gallery was not run.

## Seen

On the harness, OoT3D, entrance 0x16D with rupees: 14 shots fired, the round over, two messages, then the stick down: "Yes" before the
fix, "Nope" after it, A twice, and Link walks off. A round without a shot, and a round's own end, were never stuck. In a round the
game writes "Return" by A and does nothing with it, without the patch too.

Input test `gallery`, in a window: the movement key S, then the pad's stick, take the question to Nope and Link leaves. MM3D's town
gallery on the harness: a round, then "No thanks" by the stick.
