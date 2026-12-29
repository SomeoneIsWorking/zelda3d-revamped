---
id: 0153
title: The language waits for a game's next start
status: open
symptom: "the Language option says it takes effect from a game's next start, instead of at once"
state_items: []
tags: options,language
created: 2026-12-29
updated: 2026-12-29
---

# The language waits for a game's next start

Options, System, Language is the one option that needs a restart: a game asks the system for its language as it boots, loads that
language's messages and layouts then, and the row says so ("from a game's next start", `app/src/options_menu.cpp`). Every option is
to take effect while the game runs, and no text is to ask for a restart.

To find out per game: whether the message and layout tables can be loaded again in play (the save's own language field and the
loader each game runs at boot, in the decomp), or whether the app boots the game again by itself from a state of its own, back at
the same place. Comes after the stutter release (0139).
