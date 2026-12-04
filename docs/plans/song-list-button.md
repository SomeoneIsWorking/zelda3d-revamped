# A song list button

User, 2026-12-04 (Fedora desktop): "instead of binding songs to buttons, we can keep that but also
bind a song list button that shows songs then we can pick and play one or just play directly from
the song menu you made".

## Design
- Songs stay assignable to slots as today.
- A slot can also hold the song list: pressing it in play opens the song list; the player picks a
  song there and plays it.
- A song can also be played straight from the pause menu's Songs tab (A, Play).

## State
- 2026-12-04: the Songs tab's Play is built (song_menu.cpp) and not yet seen playing
  (docs/issues/mm3d-slot-press-does-nothing-in-runs.md). The song list button is not built.
