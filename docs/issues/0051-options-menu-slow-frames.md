---
id: 0051
title: The options over a game redo all their text every frame
status: resolved
symptom: the options menu over a running game draws slowly on a loaded host, up to about 1 s a frame
tags: app,menus,perf
created: 2026-12-09
updated: 2026-12-09
---

# The options over a game redo all their text every frame

Found 2026-12-08 by the open-issues lane's debug input tests on a loaded Fedora desktop: the
options' frames over the game took 100 to 1100 ms (docs/issues/menu-presses-lost-on-slow-frames.md,
0049, which made the menus keep presses shorter than a frame).

## Cause

`OptionsMenu::draw` (`app/src/options_menu.cpp`) and `MenuCanvas::hints`
(`app/src/menu_canvas.cpp`) set the one menu font's size before each kind of text (heading, rows,
a key cap's letters, the hint words, then back), and laid out every line again with
`TTF_CreateText` each frame. SDL3_ttf's `TTF_SetFontSize` flushes the font's glyph cache and gives
it a new generation, which empties the text engine's glyphs of it, so every frame rasterized and
uploaded every glyph again, at the window's size: 14 flushes and 35 layouts a frame on the
keyboard's hints (each key cap's letters at their own size), 2 and 23 on the pad's.

## Fix

The canvas keeps a copy of the font per size and each label laid out once, kept while the frames
draw it (`MenuCanvas::font`, `label`, `present`; docs/app.md). The options, the hints, the picker
and the folder browser present through the canvas. `MenuMeter` logs the options' cost a frame
when they close.

## Measured

`z3dmods inputtest settings` (Fedora, 1280x720 window, OoT3D: Esc's options over the game on the
keyboard, then View's with the pad), twice on each build, per frame of the options
(`scratch/lanes/flashmenu/menu/`, `compare.txt` from re-harness `perf_compare.py --field`):

| per frame, p50 | before | after |
|---|---|---|
| main thread instructions, keyboard | 46,661,631 | 227,327 |
| main thread instructions, pad | 21,233,663 | 235,519 |
| layouts, keyboard / pad | 35 / 23 | 0 / 0 |
| glyph cache flushes, keyboard / pad | 14 / 2 | 0 / 0 |
| draws, keyboard / pad | 32 / 24 | 32 / 24 |

Run-to-run spread of every p50 line: 0%. The first frame of a menu still lays everything out
(26 to 30 million instructions, max) and a frame that changes a row lays out its new text (p99
1.4 million on the keyboard). The shots of both builds are pixel-identical (`02-options.png`,
`03-options-changed.png`, `05-pad-options.png`). The meter's own cost is one counter read and four
histogram adds a frame, inside the counts above.

Left: the title picker's own titles and the folder browser's rows still set the base font's size
and lay out their lines each frame (`TitlePicker::draw`, `FolderBrowser`); they are not over a
running game and were not measured here.
