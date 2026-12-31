---
id: 0166
title: A damaged dump of one game keeps the app from starting
status: resolved
symptom: "the app quits at start with 'no title in ….3ds' when one of the two dumps is cut short, and the other game cannot be played"
state_items: []
tags: [setup, title-picker, dumps]
created: 2026-12-31
updated: 2026-12-31
---

# A damaged dump of one game keeps the app from starting

Seen 2026-12-31 on the Mac with v0.16.1: a half-copied Majora's Mask 3D file was in the folders the app knows. Its header still names the
game, but its icon and title cannot be read, and `GameLibrary::load` ended the app over that.

Fix: that game is left out of the library with an error in the log, so the picker shows it as one without a dump and asks for its folder,
and the other game plays.

Seen with the first 20 KB of Majora's dump beside a whole Ocarina: the picker says it has no dump, and Ocarina boots. For v0.18.0.

After v0.18.0: the picker says "Its file is damaged" under that game; it said "Not in the games folder", though the file is there. Seen with a cut Majora's dump.
