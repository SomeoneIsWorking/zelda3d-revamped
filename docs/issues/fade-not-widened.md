---
id: 0008
title: Fade not widened
status: resolved
symptom: a fade darkens only part of the widened top screen (the title's PRESS START, a file's page at file select)
state_items: S001
tags: oot3d,fade,top-screen
created: 2026-12-05
updated: 2026-12-08
---

# Fade not widened

User, 2026-11-27, Fedora (feedback report `20261127-124044-fade-not-widened`, z3d): the fade is not widened

User, 2026-11-27, Fedora (feedback report `20261127-124057-fade-not-widened`, z3d): the fade is not widened

## Cause

Two causes, one a report each, measured on the reports' `screens.png` (column brightness):

- `124044`, the title's PRESS START fading: the dim stops at x 40 and 360 of 400, the rows The One
  Screen gives the touch screen it draws on the top screen. The touch screen's own fade was drawn
  through that viewport. Fixed 2026-12-03 by 3a09ebc (Gameplay_Draw's touch fill through The One
  Screen's fade primitive, whose top-screen pass fills the whole screen).
- `124057`, a file's page at file select: a dark column over x 107 to 238 of 400, exactly the top
  screen's own fill squeezed five times by 0.8 (107.6 to 238.6). That is the cause of
  docs/issues/pause-open-frame.md: the `Camera2D_SetMatrices` override widened, in place, the top
  screen's own projections, which the game hands to the same 2D camera as the touch screen's
  layers, so each call squeezed them again. 2a873b7 (2026-12-03) hid it by leaving the top
  screen's fill out at file select; that stays, since the touch screen's fill already fades the
  whole top screen there and both would darken it twice.

## Fix

The override widens only the touch screen's own projection (clip y = 1 - x / 160), into a copy
(pause-open-frame.md). Title and file select fades after it, with interpolation on, every present
recorded: `scratch/lanes/pauseframe/after-interp-on-title.png` and `after-interp-on-file.png`,
no column steps across the width.

A separate flash of the file select sky, undimmed, for one tick after a file's fade to black, is on
main too: docs/issues/0048-file-start-sky-flash.md.
