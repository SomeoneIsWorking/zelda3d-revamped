---
id: 0188
title: Skipping a scene that teaches a song leaves the song unlearned
status: investigating
symptom: "Majora's Mask: after getting the ocarina on the clock tower and skipping the memory, the Song of Time does nothing"
state_items: []
tags: oot3d,mm3d,cutscene-skip,ocarina
created: 2027-01-01
updated: 2027-01-01
---

# Skipping a scene that teaches a song leaves the song unlearned

Reported on 2027-01-01 from the phone: the prompt to play is up on the clock tower, the right notes are played, and nothing happens.

**Cause.** The game gives a song when the player has repeated it after the teacher, in a text entry of the scene's script (type 2, with what the ocarina
is to do). The skip closed that entry like any text, so the song was never given. Ten scenes in Majora's Mask and all of Ocarina's lessons but the ones
an actor gives go this way. Read from the scripts of both games' scenes.

**Fix.** A skipped script gives the song of the lesson it passes (`learnSong` in both `cutscene_skip.cpp`). A Majora file that has the ocarina but
not the Song of Time gets it back in play, since nothing else in the game gives one without the other. The other songs cannot be told apart from ones not
yet reached; their teachers' scenes play again where the game allows it.

- [x] Majora's Mask, the Song of Time: seen working by the user after a skip, 2027-01-01.
- [x] Each lesson's script run in its own scene on the PC and skipped with Start, the song learned: Ocarina's nine of ten, Majora's Sonata, Goron Lullaby and
  its intro, New Wave, Oath, Healing, Epona, Soaring and Storms, 2027-01-01. Left: Ocarina's Serenade, whose room the test could not reach. In Majora's
  laboratory Start does nothing once the notes are being shown; the song is then taught as usual.
- [x] Released in v0.20.3, 2027-01-01: v0.20.2 with this fix alone.
- [x] v0.20.3's AppImage started as a player does, after it was published, 2027-01-01: files chosen in it, both games set up and started, and a saved Majora
  game loaded and walked in. A lesson was not skipped in it: its patches come from Clang 22 on GitHub, the lessons above ran on Clang 23's of the same sources.
- [ ] The two players who reported it on RecompLauncher (250965, 251656) answered, once the launcher offers v0.20.3.
