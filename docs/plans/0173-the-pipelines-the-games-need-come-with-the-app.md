---
id: 0173
title: The list of pipelines the games need comes with the app
status: planned
created: 2026-12-31
---

# The list of pipelines the games need comes with the app

Raised by the work on 0139: a pipeline a device has never built stops the draw that first needs it, 135 ms on the maintainer's phone, less on a computer. A
list of the pipelines each game uses would let the app build them before play, or beside the title screen, so that a first play has no such stops.

- The list holds what the core's own cache holds except the games' data: the pipelines' states, the fragment shaders' settings (the core makes
  those shaders itself) and the vertex shaders' settings with the hash of the game's program. The program itself is never shipped: it is taken from the player's
  own game the first time the game loads it.
- It is gathered by the unattended runs over every scene and menu (the debug warps), and its version goes with the core's.
- To settle first: how many pipelines a whole game needs, and how long a phone takes for them (150 s for a thousand, on one thread beside the game).
