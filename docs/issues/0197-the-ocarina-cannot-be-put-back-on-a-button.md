---
id: 0197
title: The ocarina cannot be put back on a button
status: resolved
symptom: "I can't equip my Ocarina from the menu: I can put songs on the buttons, but not just the Ocarina"
state_items: [S018]
tags: oot3d,mm3d,menus,songs,slots
created: 2027-01-02
updated: 2027-01-02
---

# The ocarina cannot be put back on a button

Reported by a player on Windows with v0.20.2, who had to start a song and break it off with a wrong note to play the Scarecrow's Song.

**Cause.** A new file has the ocarina on the D-pad's Down, and the Songs tab puts a song on any button, that one too. The ocarina itself was in no menu: neither
game's Items screen has a place for it.

**Fix.** The ocarina is the Songs tab's last row in both games, and on the N64-style quest page beside the songs. It goes on a button as a song does, and that
button takes it out to be played freely. In Majora's Mask it can also be taken out from the row.

Checked by `z3dmods inputtest ocarina-slot` and `ocarina-slot-mm3d`: a song put over it, the ocarina put back, and played.
