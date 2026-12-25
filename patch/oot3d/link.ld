OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_ZN7z3dmods5oot3d12stepCutsceneEPvS1_PKv)
INCLUDE symbols.ld
SECTIONS {
  /* Fixed sites in address order. */
  .patch.player_crawl kPlayerActionCrawl : { KEEP(*(.patch.player_crawl)) }
  .patch.player_push_block kPlayerActionPushBlock : { KEEP(*(.patch.player_push_block)) }
  .patch.player_update_common kPlayerUpdateCommon : { KEEP(*(.patch.player_update_common)) }
  .patch.add_glyph kTextRendererAddGlyph : { KEEP(*(.patch.add_glyph)) }
  .patch.default_char kQbfGetDefaultChar : { KEEP(*(.patch.default_char)) }
  .patch.find_glyph kQbfFindGlyph : { KEEP(*(.patch.find_glyph)) }
  .patch.cutscene_interpreter kCutsceneInterpreter : { KEEP(*(.patch.cutscene_interpreter)) }
  .patch.camera_update kCameraUpdate : { KEEP(*(.patch.camera_update)) }
  .patch.text_renderer_init kTextRendererInit : { KEEP(*(.patch.text_renderer_init)) }
  .patch.layout_text kMessageLayoutText : { KEEP(*(.patch.layout_text)) }
  .patch.instant_off kMessageTextInstantOff : { KEEP(*(.patch.instant_off)) }
  .patch.parse_next kTextParseNext : { KEEP(*(.patch.parse_next)) }
  .patch.play_update kPlayUpdate : { KEEP(*(.patch.play_update)) }
  .patch.item_node_position kItemMenuNodePosition : { KEEP(*(.patch.item_node_position)) }
  .patch.item_update_touch kItemMenuUpdateTouch : { KEEP(*(.patch.item_update_touch)) }
  .patch.item_update_cursor kItemMenuUpdateCursor : { KEEP(*(.patch.item_update_cursor)) }
  .patch.item_buttons_update kHudItemButtonsUpdateAmmo : { KEEP(*(.patch.item_buttons_update)) }
  .patch.save_entry kSramWriteSave : { KEEP(*(.patch.save_entry)) }
  .patch.load_game_return kFileSelectLoadGame + kFileSelectLoadGameReturn : { KEEP(*(.patch.load_game_return)) }
  .patch.camera2d_set_matrices kCamera2DSetMatrices : { KEEP(*(.patch.camera2d_set_matrices)) }
  .patch.touch_in_rect kTouchInRect : { KEEP(*(.patch.touch_in_rect)) }
  .patch.touch_point kTouchPointGet : { KEEP(*(.patch.touch_point)) }
  .patch.skel_anime_update kSkelAnimeUpdate : { KEEP(*(.patch.skel_anime_update)) }
  .patch.block_push kObjOshihikiPush : { KEEP(*(.patch.block_push)) }
  .patch.owl_init kEnOwlInit : { KEEP(*(.patch.owl_init)) }
  .patch.crate_push kBgSpot15RrboxPush : { KEEP(*(.patch.crate_push)) }
  .patch.top_hud_buttons kTopHudUpdateButtons : { KEEP(*(.patch.top_hud_buttons)) }
  .patch.item_buttons_draw kHudItemButtonsDraw : { KEEP(*(.patch.item_buttons_draw)) }
  .patch.item_menu_draw kItemMenuDraw : { KEEP(*(.patch.item_menu_draw)) }
  .patch.item_menu_update kItemMenuUpdate : { KEEP(*(.patch.item_menu_update)) }
  .patch.gear_menu_update kGearMenuUpdate : { KEEP(*(.patch.gear_menu_update)) }
  .patch.map_menu_update kMapMenuUpdate : { KEEP(*(.patch.map_menu_update)) }
  .patch.gear_menu_draw kGearMenuDraw : { KEEP(*(.patch.gear_menu_draw)) }
  .patch.map_menu_draw kMapMenuDraw : { KEEP(*(.patch.map_menu_draw)) }
  .patch.save_menu_draw kSaveMenuDraw : { KEEP(*(.patch.save_menu_draw)) }
  .patch.item_place_cursor kItemMenuPlaceCursor : { KEEP(*(.patch.item_place_cursor)) }
  .patch.play_destroy kGameplayDestroy : { KEEP(*(.patch.play_destroy)) }
  .patch.draw_actors kGameplayDraw + kGameplayDrawActorsCall : { KEEP(*(.patch.draw_actors)) }
  .patch.fade_primitive kFadePrimitive : { KEEP(*(.patch.fade_primitive)) }
  .patch.gear_menu_init kGearMenuInit : { KEEP(*(.patch.gear_menu_init)) }
  .patch.save_menu_init kSaveMenuInit : { KEEP(*(.patch.save_menu_init)) }
  .patch.map_menu_init kMapMenuInit : { KEEP(*(.patch.map_menu_init)) }
  .patch.file_choose_init_quads kFileChooseInitQuads : { KEEP(*(.patch.file_choose_init_quads)) }
  .patch.dialog_init_quads kDialogInitQuads : { KEEP(*(.patch.dialog_init_quads)) }
  .patch.item_menu_init kItemMenuInit : { KEEP(*(.patch.item_menu_init)) }
  .patch.rotate_y kMatrixRotateY : { KEEP(*(.patch.rotate_y)) }
  .patch.viewport kGlViewport : { KEEP(*(.patch.viewport)) }
  .patch.model_heap_alloc kMainInit + kModelHeapAlloc : { KEEP(*(.patch.model_heap_alloc)) }
  .patch.model_heap_make kMainInit + kModelHeapMake : { KEEP(*(.patch.model_heap_make)) }
  /* The One Screen 891b60e's payload (decomp docs/hud.md). Its functions overridden at their entry:
     tos_after, Gameplay_Update's tail branch to Gameplay_Draw; tos_note, PadMgr_RequestPadData's
     read of the pad word; Ocarina_Draw, the ocarina's screen on the top screen; tos_common_backdrop,
     the touch screen's backdrop; Presentation_Target and Presentation_DrawQueued, the viewports of
     its passes on the top screen. */
  tosAfter = 0x615618;
  tosBefore = 0x615538;
  tosOcarinaDrawn = 0x61174C;
  tosNote = 0x615744;
  tosOcarinaDraw = 0x610D88;
  tosBackdrop = 0x6156CC;
  tosPresentationTarget = 0x616154;
  tosDrawQueued = 0x616C10;
  .patch.base_camera tosAfter : { KEEP(*(.patch.base_camera)) }
  .patch.base_quit 0x611514 : { KEEP(*(.patch.base_quit)) }
  .patch.base_before tosBefore : { KEEP(*(.patch.base_before)) }
  .patch.base_note tosNote : { KEEP(*(.patch.base_note)) }
  .patch.base_ocarina_draw tosOcarinaDraw : { KEEP(*(.patch.base_ocarina_draw)) }
  .patch.base_backdrop tosBackdrop : { KEEP(*(.patch.base_backdrop)) }
  .patch.base_presentation_target tosPresentationTarget : { KEEP(*(.patch.base_presentation_target)) }
  .patch.base_draw_queued tosDrawQueued : { KEEP(*(.patch.base_draw_queued)) }
  /* Left inside its functions until The One Screen is built from source (docs/plans/overrides-not-patches.md):
     Ocarina_Draw's songs transform, the top screen's width it centres the song list in. */
  .patch.base_song_list_width 0x610EB0 : { KEEP(*(.patch.base_song_list_width)) }
  /* Hud_Submit's visible flag. */
  .patch.base_hud 0x612C84 : { KEEP(*(.patch.base_hud)) }
  /* Minimap_Project's mounted test. */
  .patch.base_minimap 0x6148C8 : { KEEP(*(.patch.base_minimap)) }
  . = PAYLOAD;
  .payload : { KEEP(*(.options)) *(.text*) *(.rodata*) *(.data*) }
  /* The item slots' block the app reads and writes (tools/z3dmods/slot_link.py). */
  .link : { KEEP(*(.link)) }
  .payload_zero (NOLOAD) : { *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.eh_frame*) }
}
