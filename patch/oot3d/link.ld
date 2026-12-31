OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_ZN7z3dmods5oot3d12stepCutsceneEPvS1_PKv)
INCLUDE symbols.ld
SECTIONS {
  /* Fixed sites in address order. */
  .patch.player_crawl kPlayerActionCrawl : { KEEP(*(.patch.player_crawl)) }
  .patch.player_push_block kPlayerActionPushBlock : { KEEP(*(.patch.player_push_block)) }
  .patch.owl_init kEnOwlInit : { KEEP(*(.patch.owl_init)) }
  .patch.player_update_common kPlayerUpdateCommon : { KEEP(*(.patch.player_update_common)) }
  .patch.add_glyph kTextRendererAddGlyph : { KEEP(*(.patch.add_glyph)) }
  .patch.cutscene_interpreter kCutsceneInterpreter : { KEEP(*(.patch.cutscene_interpreter)) }
  .patch.default_char kQbfGetDefaultChar : { KEEP(*(.patch.default_char)) }
  .patch.find_glyph kQbfFindGlyph : { KEEP(*(.patch.find_glyph)) }
  .patch.screen_fill kScreenFillQueue : { KEEP(*(.patch.screen_fill)) }
  .patch.camera_update kCameraUpdate : { KEEP(*(.patch.camera_update)) }
  .patch.draw_room_model kRoomDraw + kRoomDrawQueueCall : { KEEP(*(.patch.draw_room_model)) }
  .patch.text_renderer_init kTextRendererInit : { KEEP(*(.patch.text_renderer_init)) }
  .patch.sprite_quad kSpriteSetQuad : { KEEP(*(.patch.sprite_quad)) }
  .patch.layout_text kMessageLayoutText : { KEEP(*(.patch.layout_text)) }
  .patch.draw_actors kGameplayDraw + kGameplayDrawActorsCall : { KEEP(*(.patch.draw_actors)) }
  .patch.play_update kPlayUpdate : { KEEP(*(.patch.play_update)) }
  .patch.mode_select_sprite kModeSelectQueueSprite : { KEEP(*(.patch.mode_select_sprite)) }
  .patch.item_node_position kItemMenuNodePosition : { KEEP(*(.patch.item_node_position)) }
  .patch.item_update_touch kItemMenuUpdateTouch : { KEEP(*(.patch.item_update_touch)) }
  .patch.item_update_cursor kItemMenuUpdateCursor : { KEEP(*(.patch.item_update_cursor)) }
  .patch.song_notes kOcarinaScreenPlaceSongNotes : { KEEP(*(.patch.song_notes)) }
  .patch.item_buttons_draw kHudItemButtonsDraw : { KEEP(*(.patch.item_buttons_draw)) }
  .patch.item_buttons_update kHudItemButtonsUpdateAmmo : { KEEP(*(.patch.item_buttons_update)) }
  .patch.touch_point kTouchPointGet : { KEEP(*(.patch.touch_point)) }
  .patch.save_entry kSramWriteSave : { KEEP(*(.patch.save_entry)) }
  .patch.batch_offsets kQuadBatchApplyOffsets : { KEEP(*(.patch.batch_offsets)) }
  .patch.begin_2d kRendererBegin2D : { KEEP(*(.patch.begin_2d)) }
  .patch.note_touched kOcarinaScreenIsNoteTouched : { KEEP(*(.patch.note_touched)) }
  .patch.fill_black kRendererFillBlack : { KEEP(*(.patch.fill_black)) }
  .patch.transfer_target kRendererTransferTarget : { KEEP(*(.patch.transfer_target)) }
  .patch.bind_target kRendererBindTarget : { KEEP(*(.patch.bind_target)) }
  .patch.camera2d_set_matrices kCamera2DSetMatrices : { KEEP(*(.patch.camera2d_set_matrices)) }
  .patch.fade_primitive kFadePrimitive : { KEEP(*(.patch.fade_primitive)) }
  .patch.touch_in_rect kTouchInRect : { KEEP(*(.patch.touch_in_rect)) }
  .patch.skel_anime_update kSkelAnimeUpdate : { KEEP(*(.patch.skel_anime_update)) }
  .patch.rotate_y kMatrixRotateY : { KEEP(*(.patch.rotate_y)) }
  .patch.block_push kObjOshihikiPush : { KEEP(*(.patch.block_push)) }
  .patch.crate_push kBgSpot15RrboxPush : { KEEP(*(.patch.crate_push)) }
  .patch.instant_off kMessageTextInstantOff : { KEEP(*(.patch.instant_off)) }
  .patch.model_heap_alloc kMainInit + kModelHeapAlloc : { KEEP(*(.patch.model_heap_alloc)) }
  .patch.model_heap_make kMainInit + kModelHeapMake : { KEEP(*(.patch.model_heap_make)) }
  .patch.state_destroy kGameStateDestroy : { KEEP(*(.patch.state_destroy)) }
  .patch.boss_gallery_stylus kBossGalleryUpdate + kBossGalleryUpdateStylus : { KEEP(*(.patch.boss_gallery_stylus)) }
  .patch.dialog_update kDialogUpdate : { KEEP(*(.patch.dialog_update)) }
  .patch.default_name kDialogUpdate + kDialogUpdateDefaultName : { KEEP(*(.patch.default_name)) }
  .patch.touch_layer kTouchLayer0 : { KEEP(*(.patch.touch_layer)) }
  .patch.file_choose_draw kFileChooseDraw : { KEEP(*(.patch.file_choose_draw)) }
  .patch.gear_menu_update kGearMenuUpdate : { KEEP(*(.patch.gear_menu_update)) }
  .patch.gear_menu_draw kGearMenuDraw : { KEEP(*(.patch.gear_menu_draw)) }
  .patch.save_menu_draw kSaveMenuDraw : { KEEP(*(.patch.save_menu_draw)) }
  .patch.get_note kOcarinaScreenGetNote : { KEEP(*(.patch.get_note)) }
  .patch.ocarina_draw kOcarinaScreenDraw : { KEEP(*(.patch.ocarina_draw)) }
  .patch.dialog_draw kDialogDraw : { KEEP(*(.patch.dialog_draw)) }
  .patch.top_hud_buttons kTopHudUpdateButtons : { KEEP(*(.patch.top_hud_buttons)) }
  .patch.top_hud_draw kTopHudDraw : { KEEP(*(.patch.top_hud_draw)) }
  .patch.map_menu_update kMapMenuUpdate : { KEEP(*(.patch.map_menu_update)) }
  .patch.menu_backdrop_draw kMenuBackdropDraw : { KEEP(*(.patch.menu_backdrop_draw)) }
  .patch.menu_text_open kMessageOpenMenuText : { KEEP(*(.patch.menu_text_open)) }
  .patch.menu_model kTopHudSetMenuModel : { KEEP(*(.patch.menu_model)) }
  .patch.map_menu_draw kMapMenuDraw : { KEEP(*(.patch.map_menu_draw)) }
  .patch.hud_draw kHudDraw : { KEEP(*(.patch.hud_draw)) }
  .patch.item_menu_update kItemMenuUpdate : { KEEP(*(.patch.item_menu_update)) }
  .patch.item_menu_draw kItemMenuDraw : { KEEP(*(.patch.item_menu_draw)) }
  .patch.fold_select kPadMgrFoldSelect : { KEEP(*(.patch.fold_select)) }
  .patch.dialog_init_quads kDialogInitQuads : { KEEP(*(.patch.dialog_init_quads)) }
  .patch.minimap_draw kMinimapDraw : { KEEP(*(.patch.minimap_draw)) }
  .patch.item_place_cursor kItemMenuPlaceCursor : { KEEP(*(.patch.item_place_cursor)) }
  .patch.load_game_return kFileSelectLoadGame + kFileSelectLoadGameReturn : { KEEP(*(.patch.load_game_return)) }
  .patch.play_destroy kGameplayDestroy : { KEEP(*(.patch.play_destroy)) }
  .patch.message_box_init kMessageBoxInit : { KEEP(*(.patch.message_box_init)) }
  .patch.fade_out_scene kAudioFadeOutScene : { KEEP(*(.patch.fade_out_scene)) }
  .patch.view_apply_to kViewApplyTo : { KEEP(*(.patch.view_apply_to)) }
  .patch.gear_menu_init kGearMenuInit : { KEEP(*(.patch.gear_menu_init)) }
  .patch.save_menu_init kSaveMenuInit : { KEEP(*(.patch.save_menu_init)) }
  .patch.ocarina_init kOcarinaScreenInit : { KEEP(*(.patch.ocarina_init)) }
  .patch.map_menu_init kMapMenuInit : { KEEP(*(.patch.map_menu_init)) }
  .patch.file_choose_init_quads kFileChooseInitQuads : { KEEP(*(.patch.file_choose_init_quads)) }
  .patch.item_menu_init kItemMenuInit : { KEEP(*(.patch.item_menu_init)) }
  .patch.movie_touch kMovieScreenDrawTouch : { KEEP(*(.patch.movie_touch)) }
  .patch.view_perspective kViewApplyPerspective : { KEEP(*(.patch.view_perspective)) }
  .patch.flare_piece kLensFlareDrawPiece : { KEEP(*(.patch.flare_piece)) }
  .patch.message_element kMessageElementUpdate : { KEEP(*(.patch.message_element)) }
  .patch.parse_next kTextParseNext : { KEEP(*(.patch.parse_next)) }
  .patch.icon_series kMessageBoxSetText + kMessageBoxFindSeries : { KEEP(*(.patch.icon_series)) }
  . = PAYLOAD;
  .payload : { KEEP(*(.options)) *(.text*) *(.rodata*) *(.data*) }
  /* The item slots' block the app reads and writes (tools/z3dmods/slot_link.py). */
  .link : { KEEP(*(.link)) }
  .payload_zero (NOLOAD) : { *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.eh_frame*) }
}
