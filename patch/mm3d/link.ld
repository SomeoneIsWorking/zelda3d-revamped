OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_ZN7z3dmods4mm3d12stepCutsceneEPvS1_PKv)
INCLUDE symbols.ld
/* Where the screen step's stub returns to (hooks.s). */
screen_update_resume = kGameLoop + kGameLoopScreenUpdate + 4;
SECTIONS {
  /* Fixed sites in address order. */
  .patch.screen_update kGameLoop + kGameLoopScreenUpdate : { KEEP(*(.patch.screen_update)) }
  .patch.draw_queue kLayoutDrawManagerDrawQueue : { KEEP(*(.patch.draw_queue)) }
  .patch.read_touch kTouchPanelReadLatest : { KEEP(*(.patch.read_touch)) }
  .patch.play_update kPlayUpdate : { KEEP(*(.patch.play_update)) }
  .patch.cutscene_interpreter kCutsceneInterpreter : { KEEP(*(.patch.cutscene_interpreter)) }
  .patch.actor_update kActorUpdateAll : { KEEP(*(.patch.actor_update)) }
  .patch.rotate_y kMatrixRotateY : { KEEP(*(.patch.rotate_y)) }
  .patch.printer_update kPrinterUpdate : { KEEP(*(.patch.printer_update)) }
  .patch.flower_camera kPlayerUpdate + kFlowerOverFree : { KEEP(*(.patch.flower_camera)) }
  .patch.cstick_neutral kCStickNeutral : { KEEP(*(.patch.cstick_neutral)) }
  .patch.save_entry kPlaySaveAtStatue : { KEEP(*(.patch.save_entry)) }
  .patch.camera_follow kCameraFollow : { KEEP(*(.patch.camera_follow)) }
  .patch.minimap kMainScreenDrawMinimap : { KEEP(*(.patch.minimap)) }
  .patch.item_screen_update kItemScreenUpdate : { KEEP(*(.patch.item_screen_update)) }
  .patch.item_step_column kItemScreenStepColumn : { KEEP(*(.patch.item_step_column)) }
  .patch.layout_draw kLayoutDrawManagerDraw : { KEEP(*(.patch.layout_draw)) }
  .patch.message_window_draw kMessageMgrDrawWindow : { KEEP(*(.patch.message_window_draw)) }
  .patch.map_screen_draw kMapScreenDraw : { KEEP(*(.patch.map_screen_draw)) }
  .patch.item_screen_draw kItemScreenDraw : { KEEP(*(.patch.item_screen_draw)) }
  .patch.mask_screen_draw kMaskScreenDraw : { KEEP(*(.patch.mask_screen_draw)) }
  .patch.item_cursor_draw kItemScreenDrawCursor : { KEEP(*(.patch.item_cursor_draw)) }
  .patch.item_base_draw kItemScreenDrawBase : { KEEP(*(.patch.item_base_draw)) }
  .patch.present_item_draw kPresentItemDraw : { KEEP(*(.patch.present_item_draw)) }
  .patch.present_mask_draw kPresentMaskDraw : { KEEP(*(.patch.present_mask_draw)) }
  .patch.present_photo_draw kPresentPhotoDraw : { KEEP(*(.patch.present_photo_draw)) }
  .patch.lap_time_draw kLapTimeDraw : { KEEP(*(.patch.lap_time_draw)) }
  .patch.gear_screen_draw kGearScreenDraw : { KEEP(*(.patch.gear_screen_draw)) }
  .patch.ocarina_screen_draw kOcarinaScreenDraw : { KEEP(*(.patch.ocarina_screen_draw)) }
  .patch.title_screen_draw kTitleScreenDraw : { KEEP(*(.patch.title_screen_draw)) }
  .patch.file_select_draw kFileSelectScreenDraw : { KEEP(*(.patch.file_select_draw)) }
  .patch.file_start_update kFileSelectScreenUpdateStart : { KEEP(*(.patch.file_start_update)) }
  .patch.schedule_draw kScheduleScreenDraw : { KEEP(*(.patch.schedule_draw)) }
  .patch.schedule_update kScheduleScreenUpdate : { KEEP(*(.patch.schedule_update)) }
  .patch.options_update kOptionsScreenUpdate : { KEEP(*(.patch.options_update)) }
  .patch.file_select_init kFileSelectScreenInit : { KEEP(*(.patch.file_select_init)) }
  . = PAYLOAD;
  .payload : { KEEP(*(.options)) *(.text*) *(.rodata*) *(.data*) }
  /* The item slots' block the app reads and writes (tools/z3dmods/slot_link.py). */
  .link : { KEEP(*(.link)) }
  .payload_zero (NOLOAD) : { *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.eh_frame*) }
}
