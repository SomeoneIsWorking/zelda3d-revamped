---
id: 118
title: "OoT3D: BACK takes a click only on its right side"
status: investigating
symptom: "a mouse click or a finger on the left of the BACK button in a menu's corner does nothing"
state_items: S018
tags: oot3d,menus,mouse
created: 2026-12-25
updated: 2026-12-25
---

# OoT3D: BACK takes a click only on its right side

Reported 2026-12-25 from the Mac (mouse), and the day before from the phone.

Cause: BACK is drawn in the picture's corner, past the left edge of the touch screen, which lies in the middle 320 of the
picture's 400. A press left of that screen was handed to the game as column 0, and the game tests a box that begins 4 pixels in. Only the
part of the button over the touch screen itself was pressed.

Fix: `screenTouch` (app/src/game_screens.cpp) keeps a press 6 pixels inside the touch screen's edges, for the mouse and a
finger alike.

Not confirmed on the Mac yet.
