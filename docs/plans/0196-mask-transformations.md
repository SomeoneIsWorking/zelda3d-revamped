---
id: 0196
title: Mask transformations without the wait
status: done
created: 2027-01-02
---

# Mask transformations without the wait

Asked for by a player on 2027-01-02: changing form seamless and quick, as a choice; and without it, a tap on the screen to skip the scene, whose
Skip button came up only late.

The game's scene takes 398 frames (6.6 s) for a mask put on and 242 (4 s) for one taken off (decomp docs/actors.md "Link").

- [x] "Quick mask transformations" in Gameplay, on unless turned off. Link's two actions of the scene are ours (`patch/mm3d/form_change.cpp`): the
  change starts at its end, waits for the new form's object as the game does behind its white screen, and runs the ticks that are left in
  the same frame. He keeps his speed and his way if he was running. Measured: 3 to 6 frames, most of it reading the object.
- [x] A short animation in it: at once was too bare (the user, 2027-01-02). Link stands still and raises the mask to his face, the scene's own first steps
  at twice their speed and with its sounds; a soft light comes up, he is changed at its brightest, and it is gone in a quarter of a second. He is free 22 to 24 frames
  after the press (0.4 s), and runs on if he was running. A skip of the game's scene still changes him at once.
- [x] With it off, a tap anywhere ends the scene. The patch says so to the app (`tap_skips`), which shows Skip at once and takes the whole screen for it.
  A story scene is not skipped by a tap: only by its button.
- [x] A skip, by tap, button or Start, takes the same quick way from any point of the scene, in place of running the scene's ticks in one frame.

A change that the game refuses stays refused: any mask but the Zora one in deep water, Fierce Deity's in the town.

Checked on the PC: the four masks on and off, standing and running; the Zora mask on and off while swimming; six changes one after the other, the game's
memory the same after each; Start at eight moments of the scene, on and off; the tap by `z3dmods inputtest touch-mask-mm3d`.

Seen beside it, and the same in the game's own scene: a slot's first press did nothing when the game button it is put on last held an
item greyed out there, since the grey is set again only at the end of that update. Fixed the same day: such a press is given in the next update (`slot_items.cpp`).
