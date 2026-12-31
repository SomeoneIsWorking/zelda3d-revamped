---
id: 0173
title: The list of pipelines the games need comes with the app
status: in-progress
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

## Next after 0176, and in place of the skipped draws (2027-01-01)
Since core 1b515fa35 a phone leaves out what has no pipeline yet, so things come into view late. The player judged that no fix for the stutter: a picture
with parts missing is as wrong as a stop. It goes, and this plan is what replaces it.

1. The list, by the unattended runs, both games.
2. The game's vertex programs taken from the player's own files as the game is set up, matched to the list by their hashes, so that nothing has
   to be met in play first.
3. The list built as a step of setting a game up, with its progress shown, and again after an update that changes the shaders or a new driver. At about 135 ms each,
   the 270 to 1,000 pipelines seen so far would be one half to two and a half minutes on the maintainer's phone, once.
4. 1b515fa35 taken out: a pipeline that is on no list is waited for, and said in the log, so that the list can be completed.
5. To look at if 4 still shows: one general fragment shader that takes the fragment settings as data, ready from the start, drawn with while the special one is built. The picture is
   then whole at every moment.

Shown by: a first session after a new set-up on the phone's simulated driver and on the phone, with no build in play and nothing missing in the picture.

### What the lists hold (2027-01-01)
The caches the test runs left on the maintainer's PC, 72 of Ocarina and 58 of Majora, put together by id:

| | Ocarina | Majora |
| --- | --- | --- |
| The games' vertex programs | 1 | 2 |
| Fragment shaders | 341 | 925 |
| Pipelines as the core kept them apart, no dynamic states (the maintainer's phone) | 897 | 2,999 |
| The same without what says nothing | 536 | 2,084 |
| Pipelines as the core kept them apart, dynamic depth and cull states (a computer) | 881 | 2,971 |
| The same without what says nothing | 520 | 1,200 |
| Of the shader pairs, seen in one cache only | 216 of 479 | 442 of 1,149 |

- One pipeline was built under many hashes: the layout's unused bindings kept what earlier draws had left in them, and the states of a depth
  test, stencil test or blending that is off counted. The core now clears them first (`StaticPipelineInfo::Normalized`). A layout set beside the pipeline
  (`VK_EXT_vertex_input_dynamic_state`) would add little to that: 1,154 for 1,200. Not taken.
- The core turns the dynamic states off on Qualcomm's and Arm's drivers as broken. If the maintainer's phone draws right with them, its count for Majora
  goes from 2,084 to 1,200: to try there.
- Step 2 is small: one and two programs to find in the player's files. Without the built shaders in them the core's own four files are the list: it
  makes the shaders again from the settings and the programs, and leaves out a pipeline whose shader is missing.
- At 135 ms each, 536 would be a little over one minute and 2,084 about five on that phone, once.
- Many pairs were met in one run only, so the runs so far do not cover the games: step 1 has to go over every scene, and step 5 is likely to be needed.
