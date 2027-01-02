OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_ZN7z3dmods4mm3d12stepCutsceneEPvS1_PKv)
INCLUDE symbols.ld
kSaveFileReadNext = kSaveFileLoad + kSaveFileLoadRead + 4;
kSaveFileReadDone = kSaveFileLoad + kSaveFileLoadReadDone;
SECTIONS {
  /* Fixed sites in address order. */
  .patch.screens_step kUiScreensStep : { KEEP(*(.patch.screens_step)) }
  .patch.pad_read kPadReaderRead : { KEEP(*(.patch.pad_read)) }
  .patch.read_touch kTouchPanelReadLatest : { KEEP(*(.patch.read_touch)) }
  .patch.item_model kItemScreenShowText + kItemScreenShowTextModelCall : { KEEP(*(.patch.item_model)) }
  .patch.item_screen_ready kItemScreenIsReady : { KEEP(*(.patch.item_screen_ready)) }
  .patch.item_screen_prepare kItemScreenPrepare : { KEEP(*(.patch.item_screen_prepare)) }
  .patch.draw_menu_layout kLayoutRendererDrawLayout : { KEEP(*(.patch.draw_menu_layout)) }
  .patch.draw_queue kLayoutDrawManagerDrawQueue : { KEEP(*(.patch.draw_queue)) }
  .patch.draw_quads kQuadDrawManagerDrawQueue2 : { KEEP(*(.patch.draw_quads)) }
  .patch.sound_mode kSoundSetOutputMode : { KEEP(*(.patch.sound_mode)) }
  .patch.select_as_start kPadSelectAsStart : { KEEP(*(.patch.select_as_start)) }
  .patch.play_update kPlayUpdate : { KEEP(*(.patch.play_update)) }
  .patch.actor_update kActorUpdateAll : { KEEP(*(.patch.actor_update)) }
  .patch.message_window_draw kMessageMgrDrawWindow : { KEEP(*(.patch.message_window_draw)) }
  .patch.layout_draw kLayoutDrawManagerDraw : { KEEP(*(.patch.layout_draw)) }
  .patch.cutscene_interpreter kCutsceneInterpreter : { KEEP(*(.patch.cutscene_interpreter)) }
  .patch.camera_mode kCameraChangeMode : { KEEP(*(.patch.camera_mode)) }
  .patch.collision kBgCheckAllocate : { KEEP(*(.patch.collision)) }
  .patch.player_exits kPlayerHandleExits : { KEEP(*(.patch.player_exits)) }
  .patch.actor_draw kActorDrawOne : { KEEP(*(.patch.actor_draw)) }
  .patch.material_draw_blend kMaterialDrawApply + kMaterialDrawBlend : { KEEP(*(.patch.material_draw_blend)) }
  .patch.material_queue_blend kMaterialQueueApply + kMaterialQueueBlend : { KEEP(*(.patch.material_queue_blend)) }
  .patch.floor_push kSurfaceConveyorSpeed : { KEEP(*(.patch.floor_push)) }
  .patch.play_destroy kPlayDestroy : { KEEP(*(.patch.play_destroy)) }
  .patch.player_action kPlayerSetAction : { KEEP(*(.patch.player_action)) }
  .patch.printer_update kPrinterUpdate : { KEEP(*(.patch.printer_update)) }
  .patch.message_icon kMessageIconCell : { KEEP(*(.patch.message_icon)) }
  .patch.elegy kPlayerActionElegy : { KEEP(*(.patch.elegy)) }
  .patch.auto_jump kPlayerAutoJump : { KEEP(*(.patch.auto_jump)) }
  .patch.goron_roll kPlayerActionGoronRoll : { KEEP(*(.patch.goron_roll)) }
  .patch.fast_swim kPlayerActionFastSwim : { KEEP(*(.patch.fast_swim)) }
  .patch.cstick_neutral kCStickNeutral : { KEEP(*(.patch.cstick_neutral)) }
  .patch.try_fast_swim kPlayerTryFastSwim : { KEEP(*(.patch.try_fast_swim)) }
  .patch.rotate_y kMatrixRotateY : { KEEP(*(.patch.rotate_y)) }
  .patch.get_item kPlayerStepGetItem : { KEEP(*(.patch.get_item)) }
  .patch.twinmold_intro kBoss02IntroScene : { KEEP(*(.patch.twinmold_intro)) }
  .patch.gyorg_second kBoss03SecondPhaseScene : { KEEP(*(.patch.gyorg_second)) }
  .patch.gyorg_stun kBoss03StunnedAtSurface : { KEEP(*(.patch.gyorg_stun)) }
  .patch.twinmold_step kBoss02Step : { KEEP(*(.patch.twinmold_step)) }
  .patch.gyorg_update kBoss03Update : { KEEP(*(.patch.gyorg_update)) }
  .patch.gyorg_hits kBoss03CheckHits : { KEEP(*(.patch.gyorg_hits)) }
  .patch.minimap kMainScreenDrawMinimap : { KEEP(*(.patch.minimap)) }
  .patch.odolwa_guard kBoss01Guard : { KEEP(*(.patch.odolwa_guard)) }
  .patch.keeta_chase kEnBsbChase : { KEEP(*(.patch.keeta_chase)) }
  .patch.bomber_hint kEnBombersPickHint : { KEEP(*(.patch.bomber_hint)) }
  .patch.lift_wait kObjRailliftWaitForPlayer : { KEEP(*(.patch.lift_wait)) }
  .patch.save_entry kPlaySaveAtStatue : { KEEP(*(.patch.save_entry)) }
  .patch.save_file_read kSaveFileLoad + kSaveFileLoadRead : { KEEP(*(.patch.save_file_read)) }
  .patch.arrow_water kEnArrowHitWater : { KEEP(*(.patch.arrow_water)) }
  .patch.odolwa_init kBoss01Init : { KEEP(*(.patch.odolwa_init)) }
  .patch.twinmold_objects kBoss02WaitObjects : { KEEP(*(.patch.twinmold_objects)) }
  .patch.gyorg_init kBoss03Init : { KEEP(*(.patch.gyorg_init)) }
  .patch.goht_init kBossHakuginInit : { KEEP(*(.patch.goht_init)) }
  .patch.camera_follow kCameraFollow : { KEEP(*(.patch.camera_follow)) }
  .patch.tower_block kBgF40BlockUpdate : { KEEP(*(.patch.tower_block)) }
  .patch.hint_stone kHintStoneUpdate : { KEEP(*(.patch.hint_stone)) }
  .patch.ice_point kEnSeaIcepointDraw : { KEEP(*(.patch.ice_point)) }
  .patch.bomber_idle kEnBombersIdle : { KEEP(*(.patch.bomber_idle)) }
  .patch.door_idle kEnDoorIdle : { KEEP(*(.patch.door_idle)) }
  .patch.owl_idle kObjWarpstoneClosedIdle : { KEEP(*(.patch.owl_idle)) }
  .patch.map_screen_draw kMapScreenDraw : { KEEP(*(.patch.map_screen_draw)) }
  .patch.main_screen_update kMainScreenUpdate : { KEEP(*(.patch.main_screen_update)) }
  .patch.item_screen_draw kItemScreenDraw : { KEEP(*(.patch.item_screen_draw)) }
  .patch.mask_screen_draw kMaskScreenDraw : { KEEP(*(.patch.mask_screen_draw)) }
  .patch.item_step_column kItemScreenStepColumn : { KEEP(*(.patch.item_step_column)) }
  .patch.item_cursor_draw kItemScreenDrawCursor : { KEEP(*(.patch.item_cursor_draw)) }
  .patch.options_update kOptionsScreenUpdate : { KEEP(*(.patch.options_update)) }
  .patch.gear_screen_draw kGearScreenDraw : { KEEP(*(.patch.gear_screen_draw)) }
  .patch.ocarina_screen_draw kOcarinaScreenDraw : { KEEP(*(.patch.ocarina_screen_draw)) }
  .patch.title_screen_draw kTitleScreenDraw : { KEEP(*(.patch.title_screen_draw)) }
  .patch.schedule_draw kScheduleScreenDraw : { KEEP(*(.patch.schedule_draw)) }
  .patch.schedule_update kScheduleScreenUpdate : { KEEP(*(.patch.schedule_update)) }
  .patch.lap_time_draw kLapTimeDraw : { KEEP(*(.patch.lap_time_draw)) }
  .patch.file_start_update kFileSelectScreenUpdateStart : { KEEP(*(.patch.file_start_update)) }
  .patch.text_letter kTextElementAddGlyph : { KEEP(*(.patch.text_letter)) }
  .patch.ask_name kFileSelectScreenAskName : { KEEP(*(.patch.ask_name)) }
  .patch.tatl_button kPlayerTryTatl : { KEEP(*(.patch.tatl_button)) }
  .patch.fairy_hair kPlayerUpdateFairyHair : { KEEP(*(.patch.fairy_hair)) }
  .patch.fairy_hair_bone kPlayerFairyHairPlaceBone : { KEEP(*(.patch.fairy_hair_bone)) }
  .patch.form_change kPlayerActionFormChange : { KEEP(*(.patch.form_change)) }
  .patch.form_change_end kPlayerActionFormChangeEnd : { KEEP(*(.patch.form_change_end)) }
  .patch.day_scenes kEnTest4Init + kEnTest4InitCsId : { KEEP(*(.patch.day_scenes)) }
  .patch.soar_column kMapScreenUpdateSoaring + kMapScreenUpdateSoaringColumn : { KEEP(*(.patch.soar_column)) }
  .patch.soar_touched kMapScreenUpdateSoaring + kMapScreenUpdateSoaringTouch : { KEEP(*(.patch.soar_touched)) }
  .patch.letters_shown kMessageWindowUpdate + kMessageWindowUpdateShown : { KEEP(*(.patch.letters_shown)) }
  .patch.step_height kPlayerUpdate + kPlayerUpdateStepHeightFade : { KEEP(*(.patch.step_height)) }
  .patch.name_keyboard kFileSelectScreenAskName + kAskNameKeyboardCall : { KEEP(*(.patch.name_keyboard)) }
  .patch.file_select_draw kFileSelectScreenDraw : { KEEP(*(.patch.file_select_draw)) }
  .patch.file_select_init kFileSelectScreenInit : { KEEP(*(.patch.file_select_init)) }
  .patch.present_item_draw kPresentItemDraw : { KEEP(*(.patch.present_item_draw)) }
  .patch.present_mask_draw kPresentMaskDraw : { KEEP(*(.patch.present_mask_draw)) }
  .patch.item_screen_update kItemScreenUpdate : { KEEP(*(.patch.item_screen_update)) }
  .patch.item_base_draw kItemScreenDrawBase : { KEEP(*(.patch.item_base_draw)) }
  .patch.present_photo_draw kPresentPhotoDraw : { KEEP(*(.patch.present_photo_draw)) }
  .patch.update_ocarina kMessageUpdateOcarina : { KEEP(*(.patch.update_ocarina)) }
  .patch.place_grotto kEntrancePlaceTexts + 0x0A * 2 : { KEEP(*(.patch.place_grotto)) }
  .patch.place_fountain kEntrancePlaceTexts + 0x22 * 2 : { KEEP(*(.patch.place_fountain)) }
  . = PAYLOAD;
  .payload : { KEEP(*(.options)) *(.text*) *(.rodata*) *(.data*) }
  /* The item slots' block the app reads and writes (tools/z3dmods/slot_link.py). */
  .link : { KEEP(*(.link)) }
  .payload_zero (NOLOAD) : { *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.eh_frame*) }
}
