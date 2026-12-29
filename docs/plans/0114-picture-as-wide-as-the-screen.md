---
id: 0114
title: The picture as wide or as tall as the screen
status: in-progress
created: 2026-12-24
---

# The picture as wide or as tall as the screen

Asked for 2026-12-24 from the phone, whose 2728x1264 screen shows the games' 5:3 picture between black bars: the
games fill a wide screen by showing more of the world at the sides, nothing stretched. It is for every wide
screen, PC and handhelds too. Asked for again 2026-12-25 on GitHub (issue 5, Windows). Today every screen wider than 5:3 has bars at the
sides, 16:9 narrow ones and an ultrawide one broad ones.

Widened 2026-12-25: the games are to handle any screen size and shape, not only wide ones. So a window narrower than
5:3 (4:3, square, a phone held upright) is filled as well, and nothing in the code may assume 400x240.

## How it is done

The game's buffers stay 400x240. The app writes the window's shape and what cutouts cover to the slot link (`view`,
`view_safe`); the patch squeezes a picture that wide or tall into the buffers and says which it drew (`view_drawn`); the app
spreads it over the window (`app/src/screen_view`). Nothing is stretched, and no shape draws more pixels. A press outside
the touch screen's own pixels is handed over beside its place (`stylus`). `patch/common/view.hpp` is the one place of
the view's size, corners and scales.

OoT3D is done: the scene, the HUD and minimap in the corners, text, wipes, flares, the pause pages, file select, the ocarina,
the boss gallery. The scene keeps the 3DS's height and widens with the window; down to 4:3 it keeps that height too and
loses sides, because the game's rooms have no ceiling above it. Only a view taller than 4:3 shows more above and below.

## Left

- A tall phone shows the void above rooms without a ceiling, and the pages are small in its middle.
- MM3D.

## What it takes (the first list)

1. The games' 3D cameras: a wider projection, and what they cull by it (actors, rooms, effects) wide enough
   that nothing appears or vanishes inside the picture.
2. The core: the top screen's picture is 400x240 to it. It must draw and present a wider one with the same
   height, for the scene alone.
3. What is laid over the scene: the fades and flashes over the whole width; the HUD to the new corners; menus,
   the title and file select over a backdrop as wide.
4. Scenes made for 5:3: cutscenes can show what was meant to be outside. Each game's are looked at, with the
   old width where they need it.
5. Frame interpolation, the free camera, aiming and touch places at the new width.
6. An option, with the games' own 5:3 as the other choice.

7. Shapes narrower than 5:3: more of the world above and below at the same width, the HUD and the menus kept whole
   inside the narrower width.
8. The game's touch pages on the one screen (plan 0031) are placed by the screen's size, asked for in one place, so
   that a new shape moves them without a second set of numbers.

First step: one scene of OoT3D wide, with its cost on the phone counted, before the rest is planned in detail.
The phone's speed (issue 0113) comes first: a wider picture draws more.
