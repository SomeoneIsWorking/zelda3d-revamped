---
id: 0031
title: Both games on one screen by overrides
status: in-progress
created: 2026-12-03
updated: 2026-12-24
---

# Both games on one screen by overrides

User, 2026-12-03 (Fedora desktop), on the screen layout option: there is no reason to have one;
both games are to reach single screen through RE-based overrides, with no patches and no drawing
part of one screen onto the other.

## What it means
- The screen layout option goes. Each game runs on the top screen alone; the app shows that one
  screen and nothing of the touch screen.
- Each screen the game shows on its touch screen is drawn by the game on its top screen through
  our overrides of the functions that build and draw it, found by RE (decomp docs), as
  `ItemMenu_Init` and `ItemMenu_Draw` already are (overrides-not-patches.md).
- No memory patch of a literal, table or call site in the middle of a function, ours or a base
  mod's.
- Nothing draws a part of one screen on the other: no pass of the touch screen replayed onto the
  top screen, no app overlay pasting touch-screen pieces, no viewport moved to put one screen's
  draws in the other's framebuffer.

## What does it today
- OoT3D: The One Screen (base mod, `code.ips`) replays the game's touch-screen pass onto the top
  screen (its `Presentation_*` hooks: the file select and frontend passes, the promoted fades),
  draws its HUD, and patches 44 sites. Our `base_*` patches sit in its code. All of it is
  replaced by our own overrides, and The One Screen leaves the set.
- MM3D: about 30 call hooks in the screens' draw and update functions.
- Both: the mid-function patches listed in overrides-not-patches.md.

## Done
- 2026-12-03: the screen layout option removed (step 1).
- 2026-12-03: MM3D's Bombers' Notebook drawn by the game on the top screen through an override of
  `ScheduleScreen_Draw` at its entry (`patch/mm3d/notebook_screen.cpp`); no MM3D screen uses the
  side-by-side layout.
- 2026-12-03: the app's overlay layout and its pieces deleted (step 2): the window shows the top
  screen alone in both games and only maps the mouse to the stylus (`app/src/game_screens`,
  `patch/mm3d/screens.toml`; docs/app.md "One screen"). Seen: MM3D's file select, Items and Masks
  clicked on the top screen (`files-mm3d`, `gs-mm4`); OoT3D's item screen, its Map and Gear tabs
  beside the touch area (`pause-wide`).

- 2026-12-24 (the user, on their phone): what the base mods do belongs in the app itself, as
  overrides, with no mod to choose or download. That adds Project Restoration (step 5) to The One
  Screen (step 3). The texture packs stay an addition.

## Order
1. Remove the screen layout option; each set's layout is the top screen alone.
2. MM3D: every screen left on the overlay or side by side drawn by the game on the top screen;
   `ScreenOverlay` and the `overlay` layout deleted.
3. OoT3D: The One Screen's work taken over screen by screen by our overrides (HUD, file select,
   title and frontends, pause screens, fades), then The One Screen removed from the set.
4. The remaining mid-function patches in both games become overrides.
5. MM3D: a list of what Project Restoration v1.5.9 changes, each change the set relies on made as
   an override of ours, then Project Restoration removed from the set. It is GPL-2.0 and this
   project's own code is MIT: write from the decomp and the game's behaviour, not from its source.
6. The setup's download of base mods goes, with the mods folder left for texture packs alone.
