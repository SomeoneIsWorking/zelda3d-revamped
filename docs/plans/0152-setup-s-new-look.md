---
id: 0152
title: "Setup on the title screen, or in setup-ui's new look"
status: planned
created: 2026-12-29
---

# Setup on the title screen, or in setup-ui's new look

Asked for: the setup screens' look is disliked, and the one made for another port is liked. It is setup-ui 38dcec3: one
layout, to which each title gives its picture, emblem and accent colour (its `docs/design.md`).

- Move the pin (`tools/z3dmods/sources.py`), which also brings the drives to its list (0147) and the word `drives`.
- `folder_setup.cpp`: a picture, an emblem and a colour of this app's own drawing; nothing of the games' before a dump is
  chosen, for there is none yet.
- Shown as a picture before it is released. After v0.15.0 and 0139.

## First to try: the title screen is the setup
Proposed 2026-12-29: the screen that chooses a game does the setup too, so there is no other screen to learn.

- It is the first thing a new player sees, with both games on it. A game whose dump is not known stands in grey with "Choose
  your games folder"; A, Enter, a click or a tap opens the system's folder window at once.
- What is found lights up. A folder without a dump is answered on the same screen, in words, and so is an edition that does
  not work. One game found is enough to play it; the other stays grey and can be added the same way.
- Setting a game up is already done there ("Set up from your game"); its progress stays on the game's own half.
- The ocarina and the mask are read from the dumps, so before there is one each half needs a drawing of this project's.
- The list of dumps that work, with their CRC32, and the place of the saves go behind the options, not on the first screen.
- setup-ui then gives the folder window, its fallback list and the place of the data, not a screen of its own; a launcher
  that hands the dumps over sees no change.

A picture of both states is shown before it is built through.
