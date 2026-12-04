# A song list button

User, 2026-12-04 (Fedora desktop): keep songs bound to buttons, and also add a song
list button that lists the songs to pick and play, or play straight
from the song menu.

## Design
- Songs stay assignable to slots as today.
- A slot can also hold the song list: pressing it in play opens the song list; the player picks a
  song there and plays it.
- A song can also be played straight from the pause menu's Songs tab (A, Play).

## State
- 2026-12-04: the Songs tab's Play is built (song_menu.cpp) and not yet seen playing
  (docs/issues/mm3d-slot-press-does-nothing-in-runs.md). The song list button is not built.
