---
id: 0193
title: On touch, the staff of a song Link plays shows the touch buttons' pictures as its notes
status: resolved
created: 2027-01-01
---

# On touch, the staff of a song Link plays shows the touch buttons' pictures as its notes

Seen by the user on the phone (Honor VKJ-NX9, the build of 17:27), 2027-01-01, in Majora's Mask: as Link plays a learned song back, the game's own staff in
the text box has an empty circle, the targeting sight and the shield for notes. They are the play screen's touch buttons, which say nothing about a note;
an empty circle is a button whose picture is the item on it. The screen for free playing (0189) has its own notes and is not it.

Expected: notes that can be told apart and are the same as on the ocarina's own touch screen.

## Cause

The game draws the staff's notes (`OcarinaNote.mfl` in `layout/Joker.Main.gar`, one frame of its animation `switch_note_icon` a note) from the cells of
`parts.ctxb` that a text's "press L" and the like have. The set-up paints those with what the button does in play: the play screen's touch pictures on
touch, and the play keys on a keyboard. Ocarina's staff has cells keyed `note l` and so on, which on touch were drawn as a tap each
(`app/setup/imaging/prompts.cpp:Prompts::touch`).

## Fix

- `app/setup/imaging/staff_notes.cpp` points Majora's note at five cells that are clear in every language's sheet, and `sets/hud/mm3d-usa-rev1.json`
  paints them keyed `note l`, `note r`, `note y`, `note x`, `note a`.
- On touch a `note` key gives the pad's letter, as the ocarina's own touch screen has it.

## Seen

Hidden runs on the PC, 2027-01-01: the Song of Time and Epona's Song played on touch show all five notes as on the play screen, the Song of Time on the
keyboard the keys 3, 1, 2. Not yet seen on the phone, nor a song played in Ocarina.

**By colour, 2027-01-02.** The user, of the Songs pages: "for touch, I think it can be just colored notes since notes aren't assigned to buttons, for all UIs".
The ocarina's own screen, both games' Songs pages, the song list and the staff in the text box have five coloured notes on touch
(`patch/common/note_colours.hpp`), and the pad's buttons or the keys otherwise. Seen on the PC with touch: the ocarina's screen and the staff as the Song of Double Time plays.
