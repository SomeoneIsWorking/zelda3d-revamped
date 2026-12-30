---
id: 0137
title: "PlayStation button pictures in the prompts"
status: in-progress
created: 2026-12-29
---

# PlayStation button pictures in the prompts

Asked for by two players (GitHub issue 6; RecompLauncher report 242801): with a PlayStation pad the prompts show an Xbox pad's buttons. The controls
themselves are right, for SDL names the buttons by where they sit. To be built (2026-12-29).

Built 2026-12-30, both games: the app's prompts, OoT3D's sheet with a fourth cell a prompt, and a fourth texture
variant for MM3D's (`playstation`, about 50 MB with the 4K pack; it goes when plan 0132 gives MM3D a sheet).
"Button icons" under Controls is Automatic, Xbox or PlayStation (docs/app.md). The link says whose pictures in a field of its own,
`pad_art`, so what asks "is it a pad" stays as it is. Input tests `button-icons` and `button-icons-mm3d`.
Left: seen with a real PlayStation pad.

The art is done: port-assets 62fa395, `gamepad-playstation`, drawn as proposed and accepted 2026-12-30.

## Before
Every prompt for a pad is port-assets' `gamepad-xbox360` glyph, whatever pad is connected. The set is named in two
places, `kPadSet` in `app/src/prompt_art.hpp` and in `app/setup/imaging/prompts.cpp`:
- The app's own: the play HUD (`hud.cpp`, by `glyphOf` and by the names in `patch/<game>/hud.toml`) and the menus'
  hints (`menu_canvas.cpp`) load the SVGs as they run.
- OoT3D's in-game prompts are one sheet the setup draws (`sets/hud/oot3d-prompts.json`, `prompt_sheet.cpp`): 53 prompts,
  each three cells side by side for pad, keyboard and touch. The patch picks the cell by the slot link's `device`
  (`patch/oot3d/prompts.cpp`; plan 0132).
- MM3D's are still painted into copies of the game's textures, one whole variant a device (`hud.cpp`'s `kVariants`),
  which the app swaps.

## What it took, as planned
- Art in port-assets, our own like the rest, a set `gamepad-playstation` with the names the Xbox set has: cross,
  circle, square and triangle in their colours, L1, R1, L2, R2, Create or Share for `back`, Options for `start`, and the
  sticks with L3 and R3. The D-pad and the plain sticks are the Xbox set's own drawings. Its `touch-controls` set
  has the four shapes and the shoulders as white silhouettes to start from. OoT3D's prompts use 22 of the names.
  The kit has to carry the set too (`tools/z3dmods/config.py` lists the ones it takes).
- Which set: SDL tells a pad's kind (`SDL_GetGamepadType`: PS3, PS4, PS5). `PadInput` keeps it for the pad last
  pressed, and the prompts follow it as they follow the device. Steam's virtual pad reads as an Xbox one, so a choice in the
  options is needed beside it: "Button pictures: Automatic, Xbox, PlayStation".
- The app's own prompts: `kPadSet` becomes that choice, asked for at each draw; the atlas and the art cache already
  key their pictures by set and name. Small.
- OoT3D: `device` gets a fourth value (`slot_link.py`'s `DEVICES`, `HostDevice` on both sides) and each prompt a
  fourth cell. The sheet has 88 of its 256 cells free, enough for the 53, but not beside the others in its rows of
  five prompts: the table needs a place for them, or the sheet laid out again in both `prompt_sheet` files. What
  asks "is it a pad" must then take both values. The sets are made again at the update.
- MM3D: best after plan 0132 gives it a sheet of its own. Before that it is a fourth variant of each repainted
  texture, more to draw at setup and to keep on the disk, and thrown away later.
- The message texts name buttons only by icon, so no text changes.
- The input tests' pad takes a PlayStation pad's IDs on request; one scenario a game with shots of the HUD, a menu's
  hints and a message.

## Order
The art, then the app's own prompts with the option, then OoT3D's sheet, then MM3D with plan 0132.

Nintendo's pads have the same question (A and B change places with the letters); the same set choice would carry a
third set, but nobody has asked for it.
