---
id: 0192
title: Fast-forward
status: done
created: 2027-01-01
---

# Fast-forward

Asked for by a player, recorded on 2027-01-01: the game at two or four times its speed, for waiting on slow things such as the gravekeeper's
digging walk, and for crossing Hyrule Field.

- [x] One owner in the app (`FastForward`), for both games: the core's frame limit at the option's speed. Nothing of the kind was there before.
- [x] A switch, not a hold: T, LB with the left stick's click, and a button in the touch screen's top row. They are in the fixed tables until
  the controls can be chosen (plan 0134).
- [x] "Fast-forward speed" in Gameplay: Off, 2x, 3x or 4x, 2x unless chosen. Off takes the action and its button away.
- [x] The speed shows at the top of the picture while it is on; on touch its button is lit.
- [x] The sound keeps its pitch: the core stretches it meanwhile. The in-betweens stop, as the game's own ticks at twice the speed are as many.
- [x] The app's screens over a game are not sped up; the game goes on at the speed it had after them. A game starts at its own speed.

A machine that cannot run the game that fast runs it as fast as it can. The sound's stretching has only been run without a speaker.

Checked by `z3dmods inputtest fast-forward` and `fast-forward-phone`.
