---
id: 0209
title: File select shows "You traded for a Large Quiver!" where a file's place belongs
status: resolved
symptom: Majora's Mask's Start page shows the text of a Large Quiver over the plate, or of a Recovery Heart, in place of the name of a place
tags: [file-select, autosave, mm3d]
created: 2027-01-02
---
Seen on the phone on 2027-01-02, on a file that had saved by itself as Link entered the Great Fairy's Fountain.

The plate names a file's place by a table of message numbers, one an entrance scene (`gEntrancePlaceTexts`, decomp `docs/save.md` "Entrances").
The game never saves in the fountain or in a grotto, and their two entries are the numbers of other messages. Our save on
entering an area does. The fountain has the game's own "Fairy's Fountain" now, in each language, and the grottos its "?" for a
place without a name (`patch/mm3d/hooks.s`, `place_fountain` and `place_grotto`). Only what is shown was wrong: the file is whole.
