---
id: 124
title: Changing an option right after an update forgets the patch's options
status: resolved
symptom: "after an update, one change in the picker's options puts the patch's own (whistling, Quick Text, the menus) back to their defaults"
state_items: []
tags: [options, update]
created: 2026-12-25
updated: 2026-12-25
---

# Changing an option right after an update forgets the patch's options

Found 2026-12-25 on a Mac, on every system: a game whose set has to be made again, as after an update, has only the app's
own options in the picker, since the set lists the patch's. A change to one of them wrote the player's file with those
alone, and the player's choices for the patch were gone.

## Fix

`GameOptions::save` keeps every choice in the file that it does not know. `inputtest options-kept` changes the resolution
of a game without its set and reads the file: the published v0.14.0 leaves two choices in it, the fixed app all four.
