---
id: 0189
title: The ocarina's screen written anew
status: in-progress
created: 2027-01-01
---

# The ocarina's screen written anew

Asked for on 2027-01-01, when the Songs button stood in the middle of the picture: what is to be different is rewritten, not corrected from outside. So
far the game's touch page is shown small in the top left corner with its corner buttons put elsewhere.

- The app draws the screen, as it does the play screen (`app/src/hud.cpp`): the notes played on a staff, the five notes as buttons, the song list and
  the way out, laid out for the window's own size and shape, with the pictures of the device in hand. The game's two pages are not drawn and take no
  touches.
- A tap on a note plays it for as long as it is held. The list shows the learned songs with their notes; choosing one plays it.
- The patch gives the state only: the ocarina is out, the instrument, the notes heard, the songs learned, what a lesson asks for; and takes notes, a
  song and the way out. All of it goes through the link block.
- Both games have the same screen.

## Steps
- [ ] The state and the requests in the link block, both games.
- [ ] The screen for touch, the pad and the keyboard.
- [ ] The song list.
- [ ] Lessons: the teacher's notes and the player's on one staff.
- [ ] The game's pages and what moves them (`patch/mm3d/ocarina_screen.cpp`, `patch/oot3d/ocarina_{letters,pages,touch}.cpp`) taken out.
