---
id: 0025
title: Overrides instead of memory patches
status: in-progress
created: 2026-11-27
updated: 2026-12-09
---

# Overrides instead of memory patches

User, 2026-11-26 (Fedora): these patches should become overrides, meaning function overrides
instead of memory patching, memory patches are not wanted, instead of patching memory to
move items, override the function that builds the menu so it builds the menu
the way we want.

A change to the game's behaviour is a function of ours that replaces the game's at its entry
(`hooks.s`: a branch at the first instruction, checked against the game's word), never a patched
literal, table entry or call site in the middle of a function. Where ours keeps the game's work,
it runs the game's through a trampoline (the first instruction, then a branch to the second) and
changes the result.

## Where it stands
- OoT3D pause screens: done. `ItemMenu_Init`, `GearMenu_Init`, `MapMenu_Init`, `SaveMenu_Init` and
  file select's `FileChoose_InitQuads` are overridden (`pause_screens.cpp`, `top_touch_screen.cpp`):
  the game's builder runs, then `QuadBatch_SetRects` places BACK, the tabs, the bar, the panel and
  the column ours. No table is patched. The grid's cursor and stylus are the overridden
  `ItemMenu_NodePosition`, `ItemMenu_PlaceCursor`, `ItemMenu_UpdateCursor`, `ItemMenu_UpdateTouch`
  and `Touch_InRect` (`item_grid.cpp`, `pause_screens.cpp`).
- OoT3D play: the cutscene interpreter (the Start skip), `Play_Update` (our per-frame features in
  front of the game's) and `Camera_Update` (the free camera after the game's) are overridden in
  place of their call sites.
- OoT3D item screen: `ItemMenu_Draw` is ours, the game's pieces in its order with our inventory
  and slot column between them, and `HudItemButtons_UpdateAmmo` is overridden to move the grid's
  button nodes off the screen when the layout is the item screen's.
- OoT3D file select: `Camera2D_SetMatrices` is overridden and widens the touch screen's camera
  (`gTouchCamera2D`), not four calls in the layers; `TouchScreen2D_Begin`'s pass on that camera is
  widened too, so file select's sky keeps its aspect.
- OoT3D text: `TextRenderer_Init` is overridden to pass the static glyph texture's mode.
- Every other hook site has become an override of the function that owns it (2026-12-09,
  "Inventory" below). Three kinds of override keep the game's work and change its result:
  - the owner's override sets a scope that the callee's override acts in (ItemScreen_Update over
    ItemScreen_StepColumn, the screens' draws over LayoutDrawManager_Draw, Message_LayoutText over
    Text_ParseNextCharacter);
  - a callee changed for one call of one owner is told by its return address (Target_Draw's
    Matrix_RotateY, TextRenderer_AddGlyph's static QbfFont_GetDefaultChar,
    TextRenderer_FillStaticGlyphTexture's first QbfFont_FindGlyph, the fade primitive's two fills),
    where a scope would also catch the owner's other or nested calls;
  - an argument only that owner passes (queue 1 of LayoutDrawManager_DrawQueue).
- Left: four sites, each for a reason below. `hooks.s` otherwise holds only entry branches and
  their checks.

## Inventory

Every site that patched something other than a function's first instruction, at `e17cce6`,
and what it became.

OoT3D (`patch/oot3d`):

| Site | Was | Now |
|---|---|---|
| `text_element`, `instant_off` | `Message_LayoutText`'s text element and the `MessageText_InstantOff` vtable entry (Quick Text) | `Message_LayoutText`, `Text_ParseNextCharacter` and `MessageText_InstantOff` overridden (`quick_text.cpp`) |
| `static_glyph_cell` | `TextRenderer_AddGlyph`'s call of `QbfFont_GetDefaultChar` | `QbfFont_GetDefaultChar`, by its return address; `TextRenderer_AddGlyph` names the character (`font_atlas.cpp`) |
| `static_cell_glyph` | `TextRenderer_FillStaticGlyphTexture`'s call of `QbfFont_FindGlyph` | `QbfFont_FindGlyph`, by its return address (`font_atlas.cpp`) |
| `base_b_ring` | `TopHud_UpdateButtons`'s branch for a mode without a B button, taken in every mode | `TopHud_UpdateButtons`, then `QuadBatch_SetOffsets` moves the ring off (`top_hud.cpp`) |
| `base_b_item` | `TopHud_Draw`'s call of `HudItemButtons_Draw` for the B item | `HudItemButtons_Draw` skips the B button (`top_hud.cpp`) |
| `arrow_turn_*` | `Target_Draw`'s turn of the arrow, two sites | `Matrix_RotateY`, by its return address (`target_arrow.cpp`) |
| `touch_fill`, `top_fill` | `Gameplay_Draw`'s and the screen fill's calls of the fade primitive | the fade primitive, by its return address (`top_touch_screen.cpp`) |
| `song_notes` | `PadMgr_RequestPadData`'s note read | The One Screen's note function overridden (`hooks.s` `base_note`) |
| `base_camera` | The One Screen's after-draw call | its entry (`tosAfter`), to `Gameplay_Draw`'s hook |
| `base_ocarina_draw` | a call inside The One Screen's `Ocarina_Draw` | `Ocarina_Draw` overridden (`slot_column.cpp`) |
| `base_file_select_row(s)`, `base_fade_draw`, `base_touch_viewport` | literals and calls inside The One Screen's presentation | its `Presentation_Target`, `Presentation_DrawQueued` and backdrop, and `glViewport`, overridden (`top_touch_screen.cpp`) |
| `draw_actors` | `Gameplay_Draw`'s call of `Actor_DrawAll` | left: the vines lane's (`lawn_grass.cpp`) |
| `base_song_list_width` | The One Screen's `Ocarina_Draw`, the width it centres the list in (a `vldr`) | left: `Layout_Resolve` is inlined there, so no function returns the width |
| `base_hud` | The One Screen's `Hud_Submit`, its HUD's visibility | left: the result is a byte of its own state the function goes on to use |
| `base_minimap` | The One Screen's minimap, its mounted branch | left: the same, inside the minimap's own draw |

The three The One Screen sites go with a fork of The One Screen built from source (MIT), which
would carry the changes as source.

MM3D (`patch/mm3d`):

| Site | Was | Now |
|---|---|---|
| three cutscene sites | calls of the cutscene interpreter | the interpreter overridden (`cutscene_skip.cpp`) |
| `actor_update` | `Play_Update`'s call of `Actor_UpdateAll` | `Actor_UpdateAll` overridden (`base_hud.cpp`) |
| `minimap` | `MainScreen`'s call of its minimap draw | `MainScreen_DrawMinimap` overridden (`minimap.cpp`) |
| `read_touch` | `Input_ReadTouch`'s read of the stylus | `TouchPanelReader_ReadLatest` overridden (`top_touch_screen.cpp`) |
| `file_start_update`, `file_select_init` | a call and a vtable entry | `FileSelectScreen_UpdateStart` and `FileSelectScreen_Init` overridden (`file_start_page.cpp`) |
| `options_update`, `schedule_update` | vtable entries | `OptionsScreen_Update` and `ScheduleScreen_Update` overridden |
| `top_queue_1` | `Graph_DrawTopScreen`'s draw of queue 1 | `LayoutDrawManager_DrawQueue` overridden for queue 1, which only that draw passes (`top_touch_screen.cpp`) |
| `item_step_left`, `item_step_right` | `ItemScreen_Update`'s two calls of `ItemScreen_StepColumn` | both overridden, the step acting inside the update (`item_menu.cpp`) |
| 20 draw sites and `file_title_bar` | the screens' calls of `LayoutDrawManager_Draw`: map, items, masks, cursors, the items' base, gear, ocarina, title, file select | the nine draws and `LayoutDrawManager_Draw` overridden: a layout the drawing screen holds at a known field goes to ours (`layout_draws.cpp`) |
| `message_window` | `MessageMgr_DrawWindow`'s queueing of the window | the same, the window found from `MessageMgr_Get` |
| `rotate_y` (was `Target_Draw`'s arrow) | the arrow's turn | `Matrix_RotateY`, by its return address (`target_arrow.cpp`) |
| `screen_update` | `Game_Loop`'s load of the active screen before its update | left: the screen step is inline in `Game_Loop`. The only functions it calls are each screen's update through the vtable and the pad's fill before the change of screen, so no entry runs at that point for every screen |

## Proof

Input tests before (`e17cce6`) and after, each on its own copy of the same Azahar data:
`oot3d`, `slots`, `pause-wide`, `file-fade`, `gaps`, `debug` (OoT3D) and `mm3d`, `slots-mm3d`,
`masks-mm3d`, `verbs-mm3d`, `files-mm3d`, `notebook-mm3d`, `map-zoom-mm3d`, `debug-mm3d`,
`options` (MM3D) pass on both. `camera` fails on both ("mouse camera:" is never logged), so that
failure predates the change; it was the test (docs/issues/0052-camera-input-test-misses-its-job-line.md). The menus' shots match: pause-wide, gaps, verbs, files, notebook,
map zoom, the masks screen, options' pages and the first six slots shots differ in under 0.3% of
pixels. The shots that differ are the ones the tests take on a wall clock during the title, the
intro and free play. On a second pair of fresh copies, the runs reached the MM3D intro and
OoT3D's song list at different moments; what is on screen in each is a step of the same
sequence, seen at a different time. `file-fade`'s fade now covers
the whole screen, the sides and BACK included.
