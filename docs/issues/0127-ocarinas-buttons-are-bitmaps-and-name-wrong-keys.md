---
id: 0127
title: "The ocarina's Quit is a bitmap, and its keys are named wrongly on the keyboard"
status: investigating
symptom: "OoT3D's ocarina: Quit is soft; with the keyboard the notes read X, Y and B or keys that play another note"
state_items: []
tags: ocarina,hud,keyboard
created: 2026-12-25
updated: 2026-12-25
---

# The ocarina's Quit is a bitmap, and its keys are named wrongly on the keyboard

Reported 2026-12-25: the button that quits the ocarina in OoT3D should be a button to click or tap, and is a picture rather than vector
art.

Clicks and taps on it work (`inputtest ocarina-mouse`, `touch-ocarina`), but it does not look like a button of ours. Looked at with it:

- OoT3D: Quit and the song list button's letters are The One Screen's, small letters over a stretched button shell, and pad letters
  whatever is in use.
- Both games, keyboard: the notes on the ocarina, the staff and the song list were labelled with the keys their 3DS buttons have in
  play: MM3D's Y read 1, which plays L's note, and X the left mouse button, which plays nothing. The notes are 1 to 5.
- OoT3D, keyboard: The One Screen exchanges the ocarina's A and B, so 5, the highest note, put the ocarina away and Backspace played
  that note.

## Fix

- `ocarina_pages.cpp` draws Quit and the song list button's prompt from the slots' sheet, whose ring, words and prompts are vector
  art; The One Screen's are left out. The song list's staff draws its notes as the prompts of the device in use.
- The app lists the notes' keys (`z3d --keys`, table `note`) and the edit tables name them, on the ocarina's letters too.
- `PadInput` gives OoT3D's ocarina the keys' A and B exchanged, so 5 and E play the highest note and Backspace puts it away. The pad
  stays as the base mod has it.

## Left

- MM3D's staff, on the song list and as a song is played, still names the keys of play (E, the left mouse button, 1) for the notes that
  are 5, 4 and 3: its notes are cells of the text's prompt sheet, which messages use too, where OoT3D has a row for the staff alone. The
  staff's code has to draw from cells of its own; where it sets them is not found (no table of the cells or their numbers in the code).
