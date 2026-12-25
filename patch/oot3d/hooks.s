.syntax unified
.arm
@ The cutscene interpreter overridden: the Start skip, then the game's (cutscene_skip.cpp).
.section .patch.cutscene_interpreter, "ax", %progbits
    b _ZN7z3dmods5oot3d12stepCutsceneEPvS1_PKv
.section .expect.cutscene_interpreter, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Message_LayoutText, Text_ParseNextCharacter_maybe and MessageText_InstantOff overridden: Quick
@ Text (quick_text.cpp).
.section .patch.layout_text, "ax", %progbits
    b _ZN7z3dmods5oot3d10layoutTextEPvS1_PKcjS1_
.section .expect.layout_text, "", %progbits
    .word 0xE92D4FFF @ push {r0-r11, lr}
.section .patch.parse_next, "ax", %progbits
    b _ZN7z3dmods5oot3d9parseNextEPvPKc
.section .expect.parse_next, "", %progbits
    .word 0xE92D0030 @ push {r4, r5}
.section .patch.instant_off, "ax", %progbits
    b _ZN7z3dmods5oot3d10instantOffEPv
.section .expect.instant_off, "", %progbits
    .word 0xE59010D8 @ ldr r1, [r0, #216]
@ Player_UpdateCommon overridden: the right stick's switch of Z-target, then the game's
@ (target_switch.cpp).
.section .patch.player_update_common, "ax", %progbits
    b _ZN7z3dmods5oot3d18updatePlayerCommonEPvS1_S1_
.section .expect.player_update_common, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Camera_Update overridden: the free camera after the game's update (free_camera.cpp).
.section .patch.camera_update, "ax", %progbits
    b _ZN7z3dmods5oot3d12updateCameraEPvS1_
.section .expect.camera_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Play_Update overridden: our per-frame features, then the game's (play_update.cpp).
.section .patch.play_update, "ax", %progbits
    b _ZN7z3dmods5oot3d10updatePlayEPv
.section .expect.play_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Gameplay_Destroy overridden: our play state's holdings let go, then the game's (play_update.cpp).
.section .patch.play_destroy, "ax", %progbits
    b _ZN7z3dmods5oot3d11destroyPlayEPv
.section .expect.play_destroy, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ Gameplay_Draw's call of Actor_DrawAll: the actors, then the lawn's grass and the vines (lawn_grass.cpp).
.section .patch.draw_actors, "ax", %progbits
    bl _ZN7z3dmods5oot3d10drawActorsEPvS1_
.section .expect.draw_actors, "", %progbits
    .word 0xEB05FB00 @ bl Actor_DrawAll
@ Main_Init's heap for models, materials and lights: 6 MB of the system arena, where the game takes
@ 5 and Hyrule Castle's grounds left a quarter of one free (docs/issues/0089).
.section .patch.model_heap_alloc, "ax", %progbits
    mov r0, #0x600000
.section .expect.model_heap_alloc, "", %progbits
    .word 0xE3A00605 @ mov r0, #0x500000
.section .patch.model_heap_make, "ax", %progbits
    mov r2, #0x600000
.section .expect.model_heap_make, "", %progbits
    .word 0xE3A02605 @ mov r2, #0x500000
@ The fade primitive (FUN_003339e8) overridden: two fills of the whole screen (top_touch_screen.cpp).
.section .patch.fade_primitive, "ax", %progbits
    b _ZN7z3dmods5oot3d13fadePrimitiveEPvjPKfj
.section .expect.fade_primitive, "", %progbits
    .word 0xE52DE004 @ push {lr}
@ Sram_WriteSave's first instruction: every save passes here.
.section .patch.save_entry, "ax", %progbits
    b save_entry
.section .expect.save_entry, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
@ FileSelect_LoadGame's return, once the file is loaded and the respawn cleared: the resume
@ point put in, then back to its caller (resume_point.cpp).
.section .patch.load_game_return, "ax", %progbits
    b load_game_return
.section .expect.load_game_return, "", %progbits
    .word 0xE8BD8070 @ pop {r4, r5, r6, pc}
@ The One Screen's tos_after overridden, Gameplay_Update's tail branch to Gameplay_Draw: the retail
@ draw, without its orbit camera.
.section .patch.base_camera, "ax", %progbits
    b kGameplayDraw
.section .expect.base_camera, "", %progbits
    .word 0xE92D5FFF @ push {r0-r12, lr}
@ The One Screen's Ocarina_Draw overridden: the song list's slots go over it (slot_column.cpp).
.section .patch.base_ocarina_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d14drawTopOcarinaEv
.section .expect.base_ocarina_draw, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ The One Screen's Ocarina_Draw, the song list's transform: the width it centres the list in.
.section .patch.base_song_list_width, "ax", %progbits
    bl song_list_width
.section .expect.base_song_list_width, "", %progbits
    .word 0xED9F3A27 @ vldr s6, [pc, #156] (400.0)
@ The One Screen's Ocarina_Draw: on the play page too it goes past its own Quit and its letters over the
@ song list's button; ours are in ocarina_pages.cpp.
.section .patch.base_quit, "ax", %progbits
    b tosOcarinaDrawn
.section .expect.base_quit, "", %progbits
    .word 0x1A00008C @ bne 0x61174C
@ The One Screen's Tos_Before, which gives the game the pad's buttons: the song list's follow
@ (ocarina_pages.cpp).
.section .patch.base_before, "ax", %progbits
    b _ZN7z3dmods5oot3d11bridgeInputEPv
.section .expect.base_before, "", %progbits
    .word 0xE92D4830 @ push {r4, r5, fp, lr}
@ The One Screen's Hud_Submit: its HUD is never visible; ours is drawn by the app (hud.toml).
.section .patch.base_hud, "ax", %progbits
    mov r0, #0
.section .expect.base_hud, "", %progbits
    .word 0xC3A00001 @ movgt r0, #1
@ The grid's place and the game's cursor and stylus on it, ours in item_grid.cpp.
.section .patch.item_node_position, "ax", %progbits
    b _ZN7z3dmods5oot3d16itemNodePositionEiPfS1_
.section .expect.item_node_position, "", %progbits
    .word 0xE350000B @ cmp r0, #11
.section .patch.item_place_cursor, "ax", %progbits
    b _ZN7z3dmods5oot3d15placeItemCursorEv
.section .expect.item_place_cursor, "", %progbits
    .word 0xE59F30E4 @ ldr r3, [pc, #228]
.section .patch.item_update_cursor, "ax", %progbits
    b _ZN7z3dmods5oot3d16updateItemCursorEv
.section .expect.item_update_cursor, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
.section .patch.item_update_touch, "ax", %progbits
    b _ZN7z3dmods5oot3d15updateItemTouchEi
.section .expect.item_update_touch, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ The menus' builders overridden: the game's build, then our layout (pause_screens.cpp,
@ top_touch_screen.cpp). Each *Game in the text below runs the game's own.
.section .patch.item_menu_init, "ax", %progbits
    b _ZN7z3dmods5oot3d12initItemMenuEv
.section .expect.item_menu_init, "", %progbits
    .word 0xE92D43F0 @ push {r4-r9, lr}
.section .patch.gear_menu_init, "ax", %progbits
    b _ZN7z3dmods5oot3d12initGearMenuEv
.section .expect.gear_menu_init, "", %progbits
    .word 0xE92D43F0 @ push {r4-r9, lr}
.section .patch.map_menu_init, "ax", %progbits
    b _ZN7z3dmods5oot3d11initMapMenuEv
.section .expect.map_menu_init, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.save_menu_init, "ax", %progbits
    b _ZN7z3dmods5oot3d12initSaveMenuEv
.section .expect.save_menu_init, "", %progbits
    .word 0xE92D5FF0 @ push {r4-r12, lr}
.section .patch.file_choose_init_quads, "ax", %progbits
    b _ZN7z3dmods5oot3d19initFileChooseQuadsEv
.section .expect.file_choose_init_quads, "", %progbits
    .word 0xE92D5FF0 @ push {r4-r12, lr}
.section .patch.dialog_init_quads, "ax", %progbits
    b _ZN7z3dmods5oot3d15initDialogQuadsEv
.section .expect.dialog_init_quads, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ ObjOshihiki_Push overridden, and Player_Action_PushBlock after the game's (block_push.cpp).
.section .patch.block_push, "ax", %progbits
    b _ZN7z3dmods5oot3d9pushBlockEPvS1_
.section .expect.block_push, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
@ BgSpot15Rrbox_Push overridden: the castle's crates at the same pace (block_push.cpp).
.section .patch.crate_push, "ax", %progbits
    b _ZN7z3dmods5oot3d9pushCrateEPvS1_
.section .expect.crate_push, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
.section .patch.player_push_block, "ax", %progbits
    b _ZN7z3dmods5oot3d15pushBlockPlayerEPvS1_
.section .expect.player_push_block, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
@ EnOwl_Init overridden: the owl's talks left out (owl_talks.cpp).
.section .patch.owl_init, "ax", %progbits
    b _ZN7z3dmods5oot3d7initOwlEPvS1_
.section .expect.owl_init, "", %progbits
    .word 0xE92D43F0 @ push {r4-r9, lr}
@ Player_Action_Crawl overridden: Link's speed in a crawlspace (climb_speed.cpp).
.section .patch.player_crawl, "ax", %progbits
    b _ZN7z3dmods5oot3d11crawlPlayerEPvS1_
.section .expect.player_crawl, "", %progbits
    .word 0xE92D43F0 @ push {r4-r9, lr}
@ SkelAnime_Update overridden: the climbs' and crawls' animation steps scaled (climb_speed.cpp).
.section .patch.skel_anime_update, "ax", %progbits
    b _ZN7z3dmods5oot3d15updateSkelAnimeEPvS1_
.section .expect.skel_anime_update, "", %progbits
    .word 0xE92D4070 @ push {r4, r5, r6, lr}
@ Touch_InRect overridden: BACK and the tabs where the pause screens draw them (pause_screens.cpp).
.section .patch.touch_in_rect, "ax", %progbits
    b _ZN7z3dmods5oot3d11touchInRectEiiiii
.section .expect.touch_in_rect, "", %progbits
    .word 0xE92D0070 @ push {r4, r5, r6}
@ TouchPoint_Get overridden: the stylus on the ocarina's screen where its copy shows (ocarina_touch.cpp).
.section .patch.touch_point, "ax", %progbits
    b _ZN7z3dmods5oot3d10touchPointEPtS1_Ph
.section .expect.touch_point, "", %progbits
    .word 0xE59F3018 @ ldr r3, [pc, #24]
@ HudItemButtons_UpdateAmmo overridden: the item screen's grid rebuilt our way (slot_column.cpp).
.section .patch.item_buttons_update, "ax", %progbits
    b _ZN7z3dmods5oot3d17updateItemButtonsEPv
.section .expect.item_buttons_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ ItemMenu_Draw overridden: the game's pieces with ours between them (pause_screens.cpp).
@ The pause screens' updates and the gear and map screens' draws overridden: the single-screen
@ design's tabs (pause_menu.cpp); each calls the game's own through the stubs below.
.section .patch.item_menu_update, "ax", %progbits
    b _ZN7z3dmods5oot3d14updateItemMenuEPv
.section .expect.item_menu_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
.section .patch.gear_menu_update, "ax", %progbits
    b _ZN7z3dmods5oot3d14updateGearMenuEv
.section .expect.gear_menu_update, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
.section .patch.map_menu_update, "ax", %progbits
    b _ZN7z3dmods5oot3d13updateMapMenuEPv
.section .expect.map_menu_update, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.gear_menu_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d12drawGearMenuEv
.section .expect.gear_menu_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
.section .patch.map_menu_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d11drawMapMenuEv
.section .expect.map_menu_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.save_menu_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d12drawSaveMenuEv
.section .expect.save_menu_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.item_menu_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d12drawItemMenuEv
.section .expect.item_menu_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ Camera2D_SetMatrices overridden: the touch screen's projection widened while file select is up
@ (top_touch_screen.cpp).
.section .patch.camera2d_set_matrices, "ax", %progbits
    b _ZN7z3dmods5oot3d15touchProjectionEPvPfPKf
.section .expect.camera2d_set_matrices, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ The One Screen's Presentation_Target and Presentation_DrawQueued, and the game's glViewport,
@ overridden: the top screen's rows 0 to 400 for a widened touch screen (top_touch_screen.cpp).
.section .patch.base_presentation_target, "ax", %progbits
    b _ZN7z3dmods5oot3d18presentationTargetEPvj
.section .expect.base_presentation_target, "", %progbits
    .word 0xE92D4BF0 @ push {r4-r9, r11, lr}
.section .patch.base_draw_queued, "ax", %progbits
    b _ZN7z3dmods5oot3d10drawQueuedEPvPFvS1_E
.section .expect.base_draw_queued, "", %progbits
    .word 0xE92D4DF0 @ push {r4-r8, r10, r11, lr}
.section .patch.viewport, "ax", %progbits
    b _ZN7z3dmods5oot3d8viewportEiiii
.section .expect.viewport, "", %progbits
    .word 0xEE002A10 @ vmov s0, r2
@ The One Screen's tos_common_backdrop overridden: the touch screen's backdrop spread over x -40 to
@ 360 while widened.
.section .patch.base_backdrop, "ax", %progbits
    b _ZN7z3dmods5oot3d12drawBackdropEPvPFvS1_E
.section .expect.base_backdrop, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ The One Screen's Minimap_Project lifts the minimap clear of the game's B button while mounted;
@ that button is off the top screen (base_b_ring), so the minimap stays where it is on foot.
.section .patch.base_minimap, "ax", %progbits
    nop
.section .expect.base_minimap, "", %progbits
    .word 0x0A000092 @ beq: mounted
@ TopHud_UpdateButtons and HudItemButtons_Draw overridden: the game's own B button on the top screen
@ kept off it, ours shows it (top_hud.cpp, hud.toml).
.section .patch.top_hud_buttons, "ax", %progbits
    b _ZN7z3dmods5oot3d19updateTopHudButtonsEv
.section .expect.top_hud_buttons, "", %progbits
    .word 0xE92D4030 @ push {r4, r5, lr}
.section .patch.item_buttons_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d15drawItemButtonsEPv
.section .expect.item_buttons_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ The One Screen's tos_note overridden, PadMgr_RequestPadData's read of the pad word its ocarina note
@ mapping reads: the slot's song's next notes added (song_player.cpp).
.section .patch.base_note, "ax", %progbits
    b base_note
.section .expect.base_note, "", %progbits
    .word 0xE92D5FFF @ push {r0-r12, lr}
@ TextRenderer_Init overridden: every renderer keeps its font in the static glyph texture
@ (font_atlas.cpp).
.section .patch.text_renderer_init, "ax", %progbits
    b _ZN7z3dmods5oot3d16initTextRendererEPvS1_S1_jjjjj
.section .expect.text_renderer_init, "", %progbits
    .word 0xE92D5FF0 @ push {r4-r12, lr}
@ TextRenderer_AddGlyph, QbfFont_GetDefaultChar and QbfFont_FindGlyph overridden: each character's
@ cell in the static glyph texture (font_atlas.cpp).
.section .patch.add_glyph, "ax", %progbits
    b _ZN7z3dmods5oot3d8addGlyphEPvj
.section .expect.add_glyph, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.default_char, "ax", %progbits
    b _ZN7z3dmods5oot3d11defaultCharEPKv
.section .expect.default_char, "", %progbits
    .word 0xE5900004 @ ldr r0, [r0, #4]
.section .patch.find_glyph, "ax", %progbits
    b _ZN7z3dmods5oot3d9findGlyphEPKvjPv
.section .expect.find_glyph, "", %progbits
    .word 0xE92D01F0 @ push {r4-r8}
@ Matrix_RotateY overridden: Target_Draw's turn of the arrow at an in-between's place
@ (target_arrow.cpp).
.section .patch.rotate_y, "ax", %progbits
    b _ZN7z3dmods5oot3d7rotateYEPvfi
.section .expect.rotate_y, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.text
@ s0, s2 and s4 hold the transform's terms and r2 the ocarina's state.
song_list_width:
    push {r0-r5, r12, lr}
    vpush {d0-d3}
    bl _ZN7z3dmods5oot3d13songListWidthEv
    vpop {d0-d3}
    vmov s6, r0
    pop {r0-r5, r12, pc}
@ tos_note keeps every register but r0, the pad word, and sets r6 to 0.
base_note:
    push {r1, r2, r3, r4, r12, lr}
    bl base_note_game
    mov r4, r0
    bl _ZN7z3dmods5oot3d13nextSongNotesEv
    orr r0, r0, r4
    pop {r1, r2, r3, r4, r12, lr}
    bx lr
base_note_game:
    push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b tosNote + 4
save_entry:
    push {r0-r3, r12, lr}
    bl _ZN7z3dmods5oot3d10beforeSaveEv
    ldm sp, {r0, r1}
    bl _ZN7z3dmods5oot3d17recordResumePointEPvi
    pop {r0-r3, r12, lr}
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kSramWriteSave + 4
load_game_return:
    pop {r4, r5, r6, lr}
    b _ZN7z3dmods5oot3d16applyResumePointEv
@ The pause screens' updates and draws: each one's first instruction, then the rest of it.
.global _ZN7z3dmods5oot3d18itemMenuUpdateGameEPv
_ZN7z3dmods5oot3d18itemMenuUpdateGameEPv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kItemMenuUpdate + 4
.global _ZN7z3dmods5oot3d18gearMenuUpdateGameEv
_ZN7z3dmods5oot3d18gearMenuUpdateGameEv:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kGearMenuUpdate + 4
.global _ZN7z3dmods5oot3d17mapMenuUpdateGameEPv
_ZN7z3dmods5oot3d17mapMenuUpdateGameEPv:
    push {r4, r5, r6, r7, r8, lr}
    b kMapMenuUpdate + 4
.global _ZN7z3dmods5oot3d16gearMenuDrawGameEv
_ZN7z3dmods5oot3d16gearMenuDrawGameEv:
    push {r4, r5, r6, lr}
    b kGearMenuDraw + 4
.global _ZN7z3dmods5oot3d15mapMenuDrawGameEv
_ZN7z3dmods5oot3d15mapMenuDrawGameEv:
    push {r4, lr}
    b kMapMenuDraw + 4
.global _ZN7z3dmods5oot3d16saveMenuDrawGameEv
_ZN7z3dmods5oot3d16saveMenuDrawGameEv:
    push {r4, lr}
    b kSaveMenuDraw + 4
@ The game's builders: each one's first instruction, then the rest of it.
.global _ZN7z3dmods5oot3d12itemMenuGameEv
_ZN7z3dmods5oot3d12itemMenuGameEv:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kItemMenuInit + 4
.global _ZN7z3dmods5oot3d12gearMenuGameEv
_ZN7z3dmods5oot3d12gearMenuGameEv:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kGearMenuInit + 4
.global _ZN7z3dmods5oot3d11mapMenuGameEv
_ZN7z3dmods5oot3d11mapMenuGameEv:
    push {r4, lr}
    b kMapMenuInit + 4
.global _ZN7z3dmods5oot3d12saveMenuGameEv
_ZN7z3dmods5oot3d12saveMenuGameEv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b kSaveMenuInit + 4
.global _ZN7z3dmods5oot3d14fileChooseGameEv
_ZN7z3dmods5oot3d14fileChooseGameEv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b kFileChooseInitQuads + 4
.global _ZN7z3dmods5oot3d10dialogGameEv
_ZN7z3dmods5oot3d10dialogGameEv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kDialogInitQuads + 4
.global _ZN7z3dmods5oot3d12cutsceneGameEPvS1_PKv
_ZN7z3dmods5oot3d12cutsceneGameEPvS1_PKv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kCutsceneInterpreter + 4
.global _ZN7z3dmods5oot3d8playGameEPv
_ZN7z3dmods5oot3d8playGameEPv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayUpdate + 4
.global _ZN7z3dmods5oot3d11initOwlGameEPvS1_
_ZN7z3dmods5oot3d11initOwlGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kEnOwlInit + 4
.global _ZN7z3dmods5oot3d13pushCrateGameEPvS1_
_ZN7z3dmods5oot3d13pushCrateGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kBgSpot15RrboxPush + 4
.global _ZN7z3dmods5oot3d13pushBlockGameEPvS1_
_ZN7z3dmods5oot3d13pushBlockGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kPlayerActionPushBlock + 4
.global _ZN7z3dmods5oot3d9crawlGameEPvS1_
_ZN7z3dmods5oot3d9crawlGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kPlayerActionCrawl + 4
.global _ZN7z3dmods5oot3d13skelAnimeGameEPvS1_
_ZN7z3dmods5oot3d13skelAnimeGameEPvS1_:
    push {r4, r5, r6, lr}
    b kSkelAnimeUpdate + 4
.global _ZN7z3dmods5oot3d15destroyPlayGameEPv
_ZN7z3dmods5oot3d15destroyPlayGameEPv:
    push {r4, lr}
    b kGameplayDestroy + 4
.global _ZN7z3dmods5oot3d16playerCommonGameEPvS1_S1_
_ZN7z3dmods5oot3d16playerCommonGameEPvS1_S1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayerUpdateCommon + 4
.global _ZN7z3dmods5oot3d10cameraGameEPvS1_
_ZN7z3dmods5oot3d10cameraGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kCameraUpdate + 4
.global _ZN7z3dmods5oot3d15itemButtonsGameEPv
_ZN7z3dmods5oot3d15itemButtonsGameEPv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kHudItemButtonsUpdateAmmo + 4
.global _ZN7z3dmods5oot3d15setMatricesGameEPvPfPKf
_ZN7z3dmods5oot3d15setMatricesGameEPvPfPKf:
    push {r4, lr}
    b kCamera2DSetMatrices + 4
.global _ZN7z3dmods5oot3d16textRendererGameEPvS1_S1_jjjjj
_ZN7z3dmods5oot3d16textRendererGameEPvS1_S1_jjjjj:
    push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b kTextRendererInit + 4
.global _ZN7z3dmods5oot3d14layoutTextGameEPvS1_PKcjS1_
_ZN7z3dmods5oot3d14layoutTextGameEPvS1_PKcjS1_:
    push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kMessageLayoutText + 4
.global _ZN7z3dmods5oot3d13parseNextGameEPvPKc
_ZN7z3dmods5oot3d13parseNextGameEPvPKc:
    push {r4, r5}
    b kTextParseNext + 4
.global _ZN7z3dmods5oot3d14instantOffGameEPv
_ZN7z3dmods5oot3d14instantOffGameEPv:
    ldr r1, [r0, #216]
    b kMessageTextInstantOff + 4
.global _ZN7z3dmods5oot3d12addGlyphGameEPvj
_ZN7z3dmods5oot3d12addGlyphGameEPvj:
    push {r4, r5, r6, r7, r8, lr}
    b kTextRendererAddGlyph + 4
.global _ZN7z3dmods5oot3d15defaultCharGameEPKv
_ZN7z3dmods5oot3d15defaultCharGameEPKv:
    ldr r0, [r0, #4]
    b kQbfGetDefaultChar + 4
.global _ZN7z3dmods5oot3d13findGlyphGameEPKvjPv
_ZN7z3dmods5oot3d13findGlyphGameEPKvjPv:
    push {r4, r5, r6, r7, r8}
    b kQbfFindGlyph + 4
.global _ZN7z3dmods5oot3d17topHudButtonsGameEv
_ZN7z3dmods5oot3d17topHudButtonsGameEv:
    push {r4, r5, lr}
    b kTopHudUpdateButtons + 4
.global _ZN7z3dmods5oot3d19itemButtonsDrawGameEPv
_ZN7z3dmods5oot3d19itemButtonsDrawGameEPv:
    push {r4, r5, r6, lr}
    b kHudItemButtonsDraw + 4
.global _ZN7z3dmods5oot3d11rotateYGameEPvfi
_ZN7z3dmods5oot3d11rotateYGameEPvfi:
    push {r4, lr}
    b kMatrixRotateY + 4
.global _ZN7z3dmods5oot3d17fadePrimitiveGameEPvjPKfj
_ZN7z3dmods5oot3d17fadePrimitiveGameEPvjPKfj:
    push {lr}
    b kFadePrimitive + 4
.global _ZN7z3dmods5oot3d15bridgeInputGameEPv
_ZN7z3dmods5oot3d15bridgeInputGameEPv:
    push {r4, r5, fp, lr}
    b tosBefore + 4
.global _ZN7z3dmods5oot3d14topOcarinaGameEv
_ZN7z3dmods5oot3d14topOcarinaGameEv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b tosOcarinaDraw + 4
.global _ZN7z3dmods5oot3d22presentationTargetGameEPvj
_ZN7z3dmods5oot3d22presentationTargetGameEPvj:
    push {r4, r5, r6, r7, r8, r9, r11, lr}
    b tosPresentationTarget + 4
.global _ZN7z3dmods5oot3d14drawQueuedGameEPvPFvS1_E
_ZN7z3dmods5oot3d14drawQueuedGameEPvPFvS1_E:
    push {r4, r5, r6, r7, r8, r10, r11, lr}
    b tosDrawQueued + 4
.global _ZN7z3dmods5oot3d12backdropGameEPvPFvS1_E
_ZN7z3dmods5oot3d12backdropGameEPvPFvS1_E:
    push {r4, r5, r6, lr}
    b tosBackdrop + 4
.global _ZN7z3dmods5oot3d12viewportGameEiiii
_ZN7z3dmods5oot3d12viewportGameEiiii:
    vmov s0, r2
    b kGlViewport + 4
