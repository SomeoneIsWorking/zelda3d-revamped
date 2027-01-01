---
id: 0126
title: Songs played straight from the ocarina's song list
status: done
created: 2026-12-25
---

# Songs played straight from the ocarina's song list

Asked for 2026-12-25: with the ocarina out, its song list button opens the list, and a song there should be playable at once
instead of only being looked up or put on a slot. Both games.

Since 2027-01-01 the app draws the ocarina's screen with its list (docs/plans/0189-the-ocarinas-screen-is-ours.md), which replaces
the design below.

## Design

- A on the list plays the song on show: the page turns back to the one that takes notes and the song player plays it there, as a
  song's slot does (`song_player`, MM3D's `slot_items`). The page turns once A is let go, since A is a note.
- By mouse and touch: the first press shows a song, so that a slot can still take it; a press on the song already on show, or on
  the Play button, plays it.
- B puts the ocarina away from the list. OoT3D had A there, as the base mod exchanges the ocarina's A and B; the patch puts them
  right after it, on the list alone.
- A song not learned plays nothing.

## Done (2026-12-25)

OoT3D `ocarina_pages.cpp`, MM3D `ocarina_screen.cpp`. `inputtest ocarina-list` and `ocarina-list-mm3d` play a song by a second press on
it, by Play and by the key, and fail unless play goes on after each; their pictures show the song played. By touch the same buttons
stand on the list (`touch-ocarina`). Found on the way: OoT3D's page turns only when the stylus is lifted from the page's own button
(state 7 written alone goes back to the list), so a song asked for has that test answered (`songListTurns`).
