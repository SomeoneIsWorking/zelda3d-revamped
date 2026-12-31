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
@ Audio_FadeOutScene overridden: its ticks by the option (area_change.cpp).
.section .patch.fade_out_scene, "ax", %progbits
    b _ZN7z3dmods5oot3d12fadeOutSceneEv
.section .expect.fade_out_scene, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ Gameplay_Draw's call of Actor_DrawAll: the actors, then the lawn's grass and the vines (lawn_grass.cpp).
.section .patch.draw_actors, "ax", %progbits
    bl _ZN7z3dmods5oot3d10drawActorsEPvS1_
.section .expect.draw_actors, "", %progbits
    .word 0xEB05FB00 @ bl Actor_DrawAll
@ Room_Draw's call of ModelQueue_Add on a room's model: the game's grass cards or our lawn
@ (lawn_grass.cpp).
.section .patch.draw_room_model, "ax", %progbits
    blne _ZN7z3dmods5oot3d13drawRoomModelEPvS1_i
.section .expect.draw_room_model, "", %progbits
    .word 0x1B015D6D @ blne ModelQueue_Add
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
@ The fade primitive (FUN_003339e8) overridden: two fills of the whole screen (one_screen.cpp).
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
    .word 0xE8BD8070 @ The grid's place and the game's cursor and stylus on it, ours in item_grid.cpp.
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
@ one_screen.cpp). Each *Game in the text below runs the game's own.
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
.section .patch.menu_backdrop_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d14drawMenuObjectEPv
.section .expect.menu_backdrop_draw, "", %progbits
    .word 0xE59F1030 @ ldr r1, =gDrawnScreen
@ TopHud_SetMenuModel and MessageManager_OpenMenuText overridden: no spinning item or description
@ behind the room (pause_menu.cpp).
.section .patch.menu_model, "ax", %progbits
    b _ZN7z3dmods5oot3d12setMenuModelEi
.section .expect.menu_model, "", %progbits
    .word 0xE92D4070 @ push {r4, r5, r6, lr}
.section .patch.menu_text_open, "ax", %progbits
    b _ZN7z3dmods5oot3d12openMenuTextEPvji
.section .expect.menu_text_open, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.save_menu_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d12drawSaveMenuEv
.section .expect.save_menu_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.item_menu_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d12drawItemMenuEv
.section .expect.item_menu_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ Camera2D_SetMatrices overridden: the touch screen's projection widened while file select is up
@ (one_screen.cpp).
.section .patch.camera2d_set_matrices, "ax", %progbits
    b _ZN7z3dmods5oot3d15touchProjectionEPvPfPKf
.section .expect.camera2d_set_matrices, "", %progbits
    .word 0xE92D4010 @ TopHud_UpdateButtons and HudItemButtons_Draw overridden: the game's own B button on the top screen
@ kept off it, ours shows it (top_hud.cpp, hud.toml).
.section .patch.top_hud_buttons, "ax", %progbits
    b _ZN7z3dmods5oot3d19updateTopHudButtonsEv
.section .expect.top_hud_buttons, "", %progbits
    .word 0xE92D4030 @ push {r4, r5, lr}
.section .patch.item_buttons_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d15drawItemButtonsEPv
.section .expect.item_buttons_draw, "", %progbits
    .word 0xE92D4070 @ TextRenderer_Init overridden: every renderer keeps its font in the static glyph texture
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
@ Renderer_BindTarget overridden: the touch screen's pass goes on the top screen's picture while it has a page
@ to show; Renderer_TransferTarget, Renderer_FillBlack and TouchScreen2D_BeginLayer0 with it (one_screen.cpp).
.section .patch.bind_target, "ax", %progbits
    b _ZN7z3dmods5oot3d10bindTargetEPvj
.section .expect.bind_target, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
.section .patch.transfer_target, "ax", %progbits
    b _ZN7z3dmods5oot3d14transferTargetEPvj
.section .expect.transfer_target, "", %progbits
    .word 0xE92D43F8 @ push {r3-r9, lr}
.section .patch.fill_black, "ax", %progbits
    b _ZN7z3dmods5oot3d9fillBlackEPv
.section .expect.fill_black, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
.section .patch.touch_layer, "ax", %progbits
    b _ZN7z3dmods5oot3d14drawTouchLayerEv
.section .expect.touch_layer, "", %progbits
    .word 0xE92D40F0 @ push {r4-r7, lr}
@ Hud_Draw overridden: the touch screen's HUD is not drawn (one_screen.cpp).
.section .patch.hud_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d7drawHudEv
.section .expect.hud_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ ScreenFill_Queue overridden: the touch screen's fills over the whole picture (one_screen.cpp).
.section .patch.screen_fill, "ax", %progbits
    b _ZN7z3dmods5oot3d9queueFillEPvjPKfS3_jf
.section .expect.screen_fill, "", %progbits
    .word 0xE92D43F0 @ push {r4-r9, lr}
@ ModeSelect_QueueSprite overridden: the choice of quest over the title (one_screen.cpp).
.section .patch.mode_select_sprite, "ax", %progbits
    b _ZN7z3dmods5oot3d21queueModeSelectSpriteEPvS1_S1_PKf
.section .expect.mode_select_sprite, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ MovieScreen_DrawTouch overridden: the list of films on the whole picture (one_screen.cpp).
.section .patch.movie_touch, "ax", %progbits
    b _ZN7z3dmods5oot3d14drawMovieTouchEPv
.section .expect.movie_touch, "", %progbits
    .word 0xE59F2008 @ ldr r2, [pc, #8]
@ OcarinaScreen_IsNoteTouched and OcarinaScreen_GetNote overridden: the notes of the pad, a finger and a
@ song that plays itself (song_player.cpp).
.section .patch.note_touched, "ax", %progbits
    b _ZN7z3dmods5oot3d13isNoteTouchedEv
.section .expect.note_touched, "", %progbits
    .word 0xE59F0018 @ ldr r0, [pc, #24]
.section .patch.get_note, "ax", %progbits
    b _ZN7z3dmods5oot3d12ocarinaNotesEv
.section .expect.get_note, "", %progbits
    .word 0xE59F0004 @ ldr r0, [pc, #4]
@ OcarinaScreen_Init overridden: its pages' quads as the top screen shows them (ocarina_pages.cpp).
.section .patch.ocarina_init, "ax", %progbits
    b ocarina_init
.section .expect.ocarina_init, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
@ Minimap_Draw overridden: the map in the bottom right corner (minimap.cpp).
.section .patch.minimap_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d11drawMinimapEv
.section .expect.minimap_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ View_ApplyPerspective, View_ApplyTo, Renderer_Begin2D and LensFlare_DrawPiece overridden: the picture as
@ wide and as tall as the window (screen_view.cpp).
.section .patch.view_perspective, "ax", %progbits
    b _ZN7z3dmods5oot3d16applyPerspectiveEPvi
.section .expect.view_perspective, "", %progbits
    .word 0xE92D40F0 @ push {r4-r7, lr}
.section .patch.view_apply_to, "ax", %progbits
    b _ZN7z3dmods5oot3d11applyViewToEPvi
.section .expect.view_apply_to, "", %progbits
    .word 0xE92D40F0 @ push {r4-r7, lr}
.section .patch.begin_2d, "ax", %progbits
    b _ZN7z3dmods5oot3d7begin2DEPvPfS1_
.section .expect.begin_2d, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
.section .patch.flare_piece, "ax", %progbits
    b _ZN7z3dmods5oot3d14drawFlarePieceEPvPKfiff
.section .expect.flare_piece, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ QuadBatch_ApplyOffsets overridden: what a page parks beside the touch screen is not drawn (menu_quads.cpp).
.section .patch.batch_offsets, "ax", %progbits
    b _ZN7z3dmods5oot3d12applyOffsetsEj
.section .expect.batch_offsets, "", %progbits
    .word 0xE5901000 @ ldr r1, [r0]
@ BossGallery_Update, once it has the stylus's x and before it keeps the y: where the press is on the
@ picture (stylus.cpp).
.section .patch.boss_gallery_stylus, "ax", %progbits
    bl boss_gallery_stylus
.section .expect.boss_gallery_stylus, "", %progbits
    .word 0xE5870008 @ str r0, [r7, #8]
@ Dialog_Update, where it copies Link into the name of a new file (new_name.cpp).
.section .patch.default_name, "ax", %progbits
    bl _ZN7z3dmods5oot3d9offerNameEPt
.section .expect.default_name, "", %progbits
    .word 0xEBFB3285 @ bl FUN_002f48d4
@ Dialog_Update overridden: a new file's name typed on a keyboard (typed_name.cpp).
.section .patch.dialog_update, "ax", %progbits
    b _ZN7z3dmods5oot3d12updateDialogEPv
.section .expect.dialog_update, "", %progbits
    .word 0xE92D43F0 @ push {r4-r9, lr}
@ PadMgr_FoldSelect overridden: Select stays apart from Start (hud_buttons.cpp).
.section .patch.fold_select, "ax", %progbits
    b _ZN7z3dmods5oot3d10foldSelectEv
.section .expect.fold_select, "", %progbits
    .word 0xE8900006 @ ldm r0, {r1, r2}
@ TopHud_Draw overridden: the ocarina's buttons over the top screen's HUD (ocarina_pages.cpp).
.section .patch.top_hud_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d10drawTopHudEPv
.section .expect.top_hud_draw, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
@ Sprite_SetQuad, MessageElement_Update and MessageBox_Init overridden: the message text's prompt icons
@ and the staff's notes from our own sheet, for the device in use (message_prompts.cpp).
.section .patch.sprite_quad, "ax", %progbits
    b _ZN7z3dmods5oot3d13setSpriteQuadEPvS1_iPKfffffffffi
.section .expect.sprite_quad, "", %progbits
    .word 0xE92D43F0 @ push
.section .patch.icon_series, "ax", %progbits
    bl _ZN7z3dmods5oot3d10iconSeriesEPKvjPj
.section .expect.icon_series, "", %progbits
    .word 0xEBF8F62C @ bl QanFile_Find
.section .patch.message_element, "ax", %progbits
    b _ZN7z3dmods5oot3d20updateMessageElementEPvf
.section .expect.message_element, "", %progbits
    .word 0xE92D41F0 @ push
.section .patch.message_box_init, "ax", %progbits
    b _ZN7z3dmods5oot3d14initMessageBoxEPv
.section .expect.message_box_init, "", %progbits
    .word 0xE92D41F0 @ push
@ OcarinaScreen_PlaceSongNotes replaced and OcarinaScreen_Draw overridden: the pages' letters from our
@ own sheet (ocarina_letters.cpp).
.section .patch.song_notes, "ax", %progbits
    b _ZN7z3dmods5oot3d14placeSongNotesEv
.section .expect.song_notes, "", %progbits
    .word 0xE92D4FF0 @ push
.section .patch.ocarina_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d17drawOcarinaScreenEv
.section .expect.ocarina_draw, "", %progbits
    .word 0xE92D4010 @ push
@ FileChoose_Draw and Dialog_Draw overridden: BACK's button for the device in use; GameState_Destroy:
@ what it is drawn with let go (back_prompt.cpp).
.section .patch.file_choose_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d14drawFileChooseEv
.section .expect.file_choose_draw, "", %progbits
    .word 0xE92D4070 @ push
.section .patch.dialog_draw, "ax", %progbits
    b _ZN7z3dmods5oot3d10drawDialogEv
.section .expect.dialog_draw, "", %progbits
    .word 0xE92D4070 @ push
.section .patch.state_destroy, "ax", %progbits
    b _ZN7z3dmods5oot3d16destroyGameStateEPv
.section .expect.state_destroy, "", %progbits
    .word 0xE92D4010 @ push
.text
@ The game's own reads r6 as its caller left it.
ocarina_init:
    push {r4, lr}
    bl ocarina_init_game
    bl _ZN7z3dmods5oot3d16initOcarinaQuadsEv
    pop {r4, pc}
ocarina_init_game:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kOcarinaScreenInit + 4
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
.global _ZN7z3dmods5oot3d18drawMenuObjectGameEPv
_ZN7z3dmods5oot3d18drawMenuObjectGameEPv:
    ldr r1, =kDrawnScreen
    b kMenuBackdropDraw + 4
.global _ZN7z3dmods5oot3d16setMenuModelGameEi
_ZN7z3dmods5oot3d16setMenuModelGameEi:
    push {r4, r5, r6, lr}
    b kTopHudSetMenuModel + 4
.global _ZN7z3dmods5oot3d16openMenuTextGameEPvji
_ZN7z3dmods5oot3d16openMenuTextGameEPvji:
    push {r4, r5, r6, r7, r8, lr}
    b kMessageOpenMenuText + 4
.global _ZN7z3dmods5oot3d16saveMenuDrawGameEv
_ZN7z3dmods5oot3d16saveMenuDrawGameEv:
    push {r4, lr}
    b kSaveMenuDraw + 4
boss_gallery_stylus:
    str r0, [r7, #8]
    mov r0, r7
    b _ZN7z3dmods5oot3d17bossGalleryStylusEj
@ QuadBatch_ApplyOffsets' own.
.global _ZN7z3dmods5oot3d16applyOffsetsGameEj
_ZN7z3dmods5oot3d16applyOffsetsGameEj:
    ldr r1, [r0]
    b kQuadBatchApplyOffsets + 4
@ The projections' and the flare's own (screen_view.cpp): each one's first instruction, then the rest of it.
.global _ZN7z3dmods5oot3d20applyPerspectiveGameEPvi
_ZN7z3dmods5oot3d20applyPerspectiveGameEPvi:
    push {r4, r5, r6, r7, lr}
    b kViewApplyPerspective + 4
.global _ZN7z3dmods5oot3d13applyViewGameEPvi
_ZN7z3dmods5oot3d13applyViewGameEPvi:
    push {r4, r5, r6, r7, lr}
    b kViewApplyTo + 4
.global _ZN7z3dmods5oot3d11begin2DGameEPvPfS1_
_ZN7z3dmods5oot3d11begin2DGameEPvPfS1_:
    push {r4, r5, r6, lr}
    b kRendererBegin2D + 4
.global _ZN7z3dmods5oot3d18drawFlarePieceGameEPvPKfiff
_ZN7z3dmods5oot3d18drawFlarePieceGameEPvPKfiff:
    push {r4, r5, r6, lr}
    b kLensFlareDrawPiece + 4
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
.global _ZN7z3dmods5oot3d14bindTargetGameEPvj
_ZN7z3dmods5oot3d14bindTargetGameEPvj:
    push {r4, r5, r6, lr}
    b kRendererBindTarget + 4
.global _ZN7z3dmods5oot3d18transferTargetGameEPvj
_ZN7z3dmods5oot3d18transferTargetGameEPvj:
    push {r3, r4, r5, r6, r7, r8, r9, lr}
    b kRendererTransferTarget + 4
.global _ZN7z3dmods5oot3d13fillBlackGameEPv
_ZN7z3dmods5oot3d13fillBlackGameEPv:
    push {r4, r5, r6, lr}
    b kRendererFillBlack + 4
.global _ZN7z3dmods5oot3d14touchLayerGameEv
_ZN7z3dmods5oot3d14touchLayerGameEv:
    push {r4, r5, r6, r7, lr}
    b kTouchLayer0 + 4
.global _ZN7z3dmods5oot3d13queueFillGameEPvjPKfS3_jf
_ZN7z3dmods5oot3d13queueFillGameEPvjPKfS3_jf:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kScreenFillQueue + 4
.global _ZN7z3dmods5oot3d15queueSpriteGameEPvS1_S1_PKf
_ZN7z3dmods5oot3d15queueSpriteGameEPvS1_S1_PKf:
    push {r4, r5, r6, lr}
    b kModeSelectQueueSprite + 4
.global _ZN7z3dmods5oot3d15drawMinimapGameEv
_ZN7z3dmods5oot3d15drawMinimapGameEv:
    push {r4, lr}
    b kMinimapDraw + 4
.global _ZN7z3dmods5oot3d10topHudGameEPv
_ZN7z3dmods5oot3d10topHudGameEPv:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kTopHudDraw + 4
@ What the prompts' overrides call of the game's: each one's first instruction, then the rest of it.
.global _ZN7z3dmods5oot3d17setSpriteQuadGameEPvS1_iPKfffffffffi
_ZN7z3dmods5oot3d17setSpriteQuadGameEPvS1_iPKfffffffffi:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kSpriteSetQuad + 4
.global _ZN7z3dmods5oot3d18messageElementGameEPvf
_ZN7z3dmods5oot3d18messageElementGameEPvf:
    push {r4, r5, r6, r7, r8, lr}
    b kMessageElementUpdate + 4
.global _ZN7z3dmods5oot3d14messageBoxGameEPv
_ZN7z3dmods5oot3d14messageBoxGameEPv:
    push {r4, r5, r6, r7, r8, lr}
    b kMessageBoxInit + 4
.global _ZN7z3dmods5oot3d21ocarinaScreenDrawGameEv
_ZN7z3dmods5oot3d21ocarinaScreenDrawGameEv:
    push {r4, lr}
    b kOcarinaScreenDraw + 4
.global _ZN7z3dmods5oot3d18fileChooseDrawGameEv
_ZN7z3dmods5oot3d18fileChooseDrawGameEv:
    push {r4, r5, r6, lr}
    b kFileChooseDraw + 4
.global _ZN7z3dmods5oot3d16dialogUpdateGameEPv
_ZN7z3dmods5oot3d16dialogUpdateGameEPv:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kDialogUpdate + 4
.global _ZN7z3dmods5oot3d14dialogDrawGameEv
_ZN7z3dmods5oot3d14dialogDrawGameEv:
    push {r4, r5, r6, lr}
    b kDialogDraw + 4
.global _ZN7z3dmods5oot3d20gameStateDestroyGameEPv
_ZN7z3dmods5oot3d20gameStateDestroyGameEPv:
    push {r4, lr}
    b kGameStateDestroy + 4
.global _ZN7z3dmods5oot3d15noteTouchedGameEv
_ZN7z3dmods5oot3d15noteTouchedGameEv:
    ldr r0, =kOcarinaScreen
    b kOcarinaScreenIsNoteTouched + 4
.ltorg
