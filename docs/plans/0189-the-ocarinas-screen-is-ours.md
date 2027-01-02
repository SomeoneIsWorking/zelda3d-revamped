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

## Looked at on the Mac, 2027-01-01, and put right

- [x] Notes played freely were on no staff, and their buttons lay over Link: the games count an ocarina played freely as a text
  (`textUp` of both patches), so `Hud::showOcarina` lent `HudPen` a box that is not there. It lends one only for a lesson now, and `HudPen`
  no longer says whether a text is up.
- [x] Long key names (Backspace, Return) ran out of their plates and off the window: a key's cap is as wide as its name, wherever the HUD
  draws one (`Hud::promptWide`).
- [x] The picture of the ocarina the game's page had is back (the user missed it, 2027-01-01): the instrument in hand at the foot, with the
  note buttons on it for the pad and the keyboard (on the ocarina's holes as they lie on a pad, on a drum or a bell each, along the
  guitar; a straight row over it was refused by the user) and between the thumbs on touch, and the staff over it. MM3D's four are each form's own;
  OoT3D's files have one painting, which its page showed for both ocarinas too. They are made solid: the game's are thin in places, for a dark page.
- [x] The art pin lacked the bubble Majora's Mask's HUD names, so a fresh checkout did not start that game.
- [x] A hidden run's buttons did not reach the app's own pages (`PadInput::setButtons`).

## 2027-01-02

- [x] The song list no longer puts a song on a button, and the page behind it is gone, on every device: the pause menu's Songs page does that (the user:
  "not needed imo because we can already do that from the menu").
- [x] On touch the notes lie on the instrument too (the user: "place these on the ocarina please"), which is half as tall again there. In a lesson, whose
  text has the instrument's place, they stay under the thumbs.
- [x] On touch the notes are told by colour everywhere (docs/issues/0193).
