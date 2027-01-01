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
- [x] The state and the requests in the link block, both games.
- [x] The screen for touch, the pad and the keyboard: written, to be seen.
- [x] The song list: written, to be seen.
- [ ] Lessons: the teacher's notes and the player's on one staff. For now the game's own staff shows them in its text box.
- [x] The game's pages and what moved them taken out.

## Looked at on the Mac, 2027-01-01

It runs in both games: taking it out, the rings of played notes, the list, a song put on a button, the way back, the pictures of the pad, the keyboard and
touch. Wrong there:
- [ ] Notes played freely are on no staff, and their buttons lie over Link: a text box is taken to be up while none is. The games count
  an ocarina played freely as a text (`textUp` of both patches), so `Hud::draw` lends `HudPen` a box that is not there.
- [ ] Long key names (Backspace, Return) run out of their plates and off the window.
- [ ] The picture of the ocarina the game's page had is gone and is missed (the user, 2027-01-01): the new screen shows the instrument again.
- [ ] The art pin lacks the bubble Majora's Mask's HUD names, so a fresh checkout does not start that game.
- [ ] A hidden run's buttons do not reach the app's own pages.
