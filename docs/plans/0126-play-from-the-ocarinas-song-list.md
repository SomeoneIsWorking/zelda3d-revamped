---
id: 0126
title: Songs played straight from the ocarina's song list
status: in-progress
created: 2026-12-25
---

# Songs played straight from the ocarina's song list

Asked for 2026-12-25: with the ocarina out, its song list button opens the list, and a song there should be playable at once
instead of only being looked up or put on a slot. Both games.

## Design

- A on the list plays the song on show: the page turns back to the one that takes notes and the song player plays it there, as a
  song's slot does (`song_player`, MM3D's `slot_items`). The page turns once A is let go, since A is a note.
- By mouse and touch: the first press shows a song, so that a slot can still take it; a press on the song already on show, or on
  the Play button, plays it.
- B puts the ocarina away from the list. OoT3D had A there, as the base mod exchanges the ocarina's A and B; the patch puts them
  right after it, on the list alone.
- A song not learned plays nothing.

## State (2026-12-25, before a restart of the PC)

Everything of 0126, 0127 and the data folder choice (0128) is written and not committed: the main checkout's tree, both decomp
submodules' trees and `~/repo/shared/setup-ui`'s tree.

- MM3D: `inputtest ocarina-list-mm3d` and `ocarina-keys-mm3d` pass; their pictures are not looked at yet.
- OoT3D: every ocarina test ended in a crash. The hook at `base_quit` branched to a bare number, which the assembler takes relative to
  the hook; it names a symbol of `link.ld` now (`tosOcarinaDrawn`), and the patch builds. Not installed or tested since.

Next: `z3dmods install oot3d mm3d`; `inputtest` `ocarina-list`, `ocarina-keys`, `ocarina-mouse`, `touch-ocarina`, `slots` and `hum`,
each also with `-mm3d`; look at the pictures; the static check; push both decomps, then this repo; the APK for the phone.
