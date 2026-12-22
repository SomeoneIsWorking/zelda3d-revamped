---
id: 0034
title: The title picker
status: in-progress
created: 2026-11-17
updated: 2026-12-22
---

# The title picker

Redesigned 2026-12-22, when the user found the picker slow: no game runs in it and nothing slants.
Each game is shown by an item of its own, read from the player's dump and drawn by the app.

## Behaviour

- Side by side: the Ocarina of Time for OoT3D, Majora's Mask for MM3D.
- The selected game's item turns, in colour, larger and with a light behind it that swells and fades, with the game's title under it. The other's
  is still, facing the player, grey, and has no title.
- Left and right (pad, keys) or a click on the other side select. A, Start, Enter or a click on the
  selected side picks: the other item fades, then the game starts. One game: its item in the middle.
- X opens the selected game's options. A game not set up yet shows its item too; picking it sets it up.
- A dump its item cannot be read from shows the game's title in its place, selected or not; picking it says what
  is wrong with the dump (`inputtest setup-wrong-dump`).

## Design

- `app/src/title_item`: the model (OoT3D `actor/zelda_gi_ocarina.zar`, MM3D's
  `actors/zelda2_dmask.gar.lzs`) through the setup library's readers, lit by vertex with a highlight
  and drawn by the canvas's SDL renderer, its triangles far to near, at twice its size.
- `app/src/title_picker`: the two sides, their easing, the pick. The game is loaded after the pick.

## Before (2026-11-17 to 2026-12-22)

Both games ran on a stage split by a slanted edge: two emulated systems loaded before the first
input was read (about 2.3 s on the Fedora desktop), the selected one stepped inside the picker's own loop and its top
screen read back and uploaded again each frame, so the picker moved no faster than the game ran. A pick played on
without a load; now the game loads after it. The core still holds more than one system
(`System::MakeCurrent`) and renders off the window (`present_to_window`), which the options over a
game use.

## Status

Built 2026-12-22. Seen (`z3dmods inputtest stage`, Fedora desktop, 1280x720): both items, each selected, turned
to its back and still; the picker drew 473 frames in 7.9 s, held by vsync, at 4.2 million instructions a frame
(median) on its own thread, and read keys at once. Left: a look on the Ally's screen and the tablet's.
