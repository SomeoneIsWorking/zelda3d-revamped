---
id: 65
title: zelda3d-revamped: a custom UI for the picker and options
status: in-progress
created: 2026-12-21
---

# zelda3d-revamped: a custom UI for the picker and options

Asked for 2026-12-21 (Fedora PC): the game ports' UIs are poor. Their menus were modelled on
Dusklight's RmlUi layout; Dusklight's own UI is good, but the copies came out badly. Every game
gets a new custom UI instead. The same request covers the PSX titles (psxport plan 0237),
X-Men Legends II, Little Fighter 2 and zelda3d-revamped.

## Design

- The toolkit is not the problem: RmlUi can stay where it is used. What each game needs is a
  menu tailored to it and properly organized: settings grouped into submenus that open into their
  own pages, rather than long flat rows on a few tabs.
- Covers what zelda3d-revamped draws itself: the title picker and the options screen on the SDL menu canvas (`app/src/menu_canvas.*`, `options_menu.*`, `game_screens.*`), and the RmlUi bug report screen (`app/src/rml_host.*`).
- A fresh design that fits this game's look (its fonts, colours, frames and layout), not copied
  from Dusklight or another project.
- Behaviour and data (settings, bindings, rows) stay with their owners; only how they are
  presented is replaced.
- Generic art (button prompts, device icons) still comes from `port-assets`.
- Shown as frames from the running game, one option at a time; after two rejected options, a
  numbered sheet of choices.

- Settled 2026-12-22 for the options (Escape) screen: it should resemble the game's menus, or the
  custom inventory we have; built as the second, a sibling of the single-screen pause menus: their paper
  panel, gold frame, tabs, cursor and footer, in each game's own typeface.

## Progress

- 2026-12-22, the options screen (`app/src/options_menu.*`): the categories are the header's tabs (LB
  and RB, Q and E, or the mouse), the rows are cells under them with the gold cursor, the prompts
  are in the footer, and one Back closes it. Colours and places are `tools/z3dmods/menu_atlas.py`'s,
  drawn by `MenuCanvas::box` at the window's resolution. The typefaces are `app/fonts`' Arimo Medium
  (OoT3D) and Jost SemiBold (MM3D), one weight of each of `sets/fonts`.
- 2026-12-22, submenus: options that belong together open as a page of their tab. Gameplay: Cutscenes
  and text, Faster actions, Saving; Controls: Camera, then targeting and the mouse; Display:
  Picture, HUD and menus, World (stepped stairs moved here, vines, the texture pack).
- Left: the title picker, the name entry (`keyboard_screen`), the folder screens and the bug report.

## Done when

The game shows its new menu in the running product and the old layout is gone from what players
see.
