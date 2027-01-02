.syntax unified
.arm
@ Addresses are the game's own USA Rev 1 (1.1) ones, by name (decomp/mm3d symbols/usa_rev1.csv).
@ The cutscene interpreter overridden: the Start skip, then the game's (cutscene_skip.cpp).
.section .patch.cutscene_interpreter, "ax", %progbits
    b _ZN7z3dmods4mm3d12stepCutsceneEPvS1_PKv
.section .expect.cutscene_interpreter, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Actor_UpdateAll overridden: once a frame in play, the game's A button hidden first (base_hud.cpp).
.section .patch.actor_update, "ax", %progbits
    b _ZN7z3dmods4mm3d12updateActorsEPvS1_
.section .expect.actor_update, "", %progbits
    .word 0xE92D4FF3 @ push {r0, r1, r4-r11, lr}
@ Play_SaveAtStatue's first instruction: both statues' saves pass here.
.section .patch.save_entry, "ax", %progbits
    b save_entry
.section .expect.save_entry, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
@ SaveFile_Load's read of the card, which a play kept over a boot takes the place of (kept_play.cpp).
.section .patch.save_file_read, "ax", %progbits
    b save_file_read
.section .expect.save_file_read, "", %progbits
    .word 0xE5900008 @ ldr r0, [r0, #8]
@ Play_Update overridden, every frame of a play state, a touch screen up or not: our per-frame
@ features, then the game's (play_update.cpp).
.section .patch.play_update, "ax", %progbits
    b _ZN7z3dmods4mm3d10updatePlayEPv
.section .expect.play_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Camera_Follow's first instruction, the camera the C-stick turns; r0 is the camera.
.section .patch.camera_follow, "ax", %progbits
    b _ZN7z3dmods4mm3d12followCameraEPv
.section .expect.camera_follow, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Input_CStickNeutral's first instruction; r0 is the play state's input.
.section .patch.cstick_neutral, "ax", %progbits
    b cstick_neutral
.section .expect.cstick_neutral, "", %progbits
    .word 0xE2800058 @ add r0, r0, #0x58
@ MessageIcon_Cell overridden: the messages' icon codes of ours beside the game's (message_icons.cpp).
.section .patch.message_icon, "ax", %progbits
    b _ZN7z3dmods4mm3d15messageIconCellEj
.section .expect.message_icon, "", %progbits
    .word 0xE59F1004 @ ldr r1, the table
@ MessagePrinter_Update's first instruction; r0 is the printer, s0 the frame's seconds.
.section .patch.printer_update, "ax", %progbits
    b printer_update
.section .expect.printer_update, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ MainScreen_DrawMinimap overridden: the game's minimap moved to the top screen (minimap.cpp).
.section .patch.minimap, "ax", %progbits
    b _ZN7z3dmods4mm3d11drawMinimapEPv
.section .expect.minimap, "", %progbits
    .word 0xE59F101C @ ldr r1, [pc, #28]
@ Matrix_RotateY overridden: Target_Draw's turn of the arrow at an in-between's place
@ (target_arrow.cpp).
.section .patch.rotate_y, "ax", %progbits
    b _ZN7z3dmods4mm3d7rotateYEPvfi
.section .expect.rotate_y, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.text
printer_update:
    push {r0-r3, r12, lr}
    vpush {d0}
    bl _ZN7z3dmods4mm3d16quickTextPrinterEPv
    vpop {d0}
    pop {r0-r3, r12, lr}
    push {r4, lr}
    b kPrinterUpdate + 4
cstick_neutral:
    push {r0-r3, r12, lr}
    bl _ZN7z3dmods4mm3d12mouseTurningEv
    cmp r0, #0
    pop {r0-r3, r12, lr}
    movne r0, #0
    bxne lr
    add r0, r0, #0x58
    b kCStickNeutral + 4
@ The game's Camera_Follow.
.global _ZN7z3dmods4mm3d16followCameraGameEPv
_ZN7z3dmods4mm3d16followCameraGameEPv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kCameraFollow + 4
@ The game's Matrix_RotateY.
.text
.global _ZN7z3dmods4mm3d11rotateYGameEPvfi
_ZN7z3dmods4mm3d11rotateYGameEPvfi:
    push {r4, lr}
    b kMatrixRotateY + 4
@ The game's Play_Update.
.global _ZN7z3dmods4mm3d8playGameEPv
_ZN7z3dmods4mm3d8playGameEPv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayUpdate + 4
@ r0 and r4 are the writer; what follows reads r4 again only without the read.
save_file_read:
    ldr r0, [r4, #8]
    bl _ZN7z3dmods4mm3d12takeKeptFileEPKv
    cmp r0, #0
    bne kSaveFileReadDone
    ldr r0, [r4, #8]
    b kSaveFileReadNext
save_entry:
    push {r0-r3, r12, lr}
    bl _ZN7z3dmods4mm3d10beforeSaveEv
    pop {r0-r3, r12, lr}
    push {r4, r5, r6, r7, r8, lr}
    b kPlaySaveAtStatue + 4
@ The game's cutscene interpreter.
.text
.global _ZN7z3dmods4mm3d12cutsceneGameEPvS1_PKv
_ZN7z3dmods4mm3d12cutsceneGameEPvS1_PKv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kCutsceneInterpreter + 4
@ The game's Actor_UpdateAll.
.text
.global _ZN7z3dmods4mm3d18actorUpdateAllGameEPvS1_
_ZN7z3dmods4mm3d18actorUpdateAllGameEPvS1_:
    push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kActorUpdateAll + 4
@ The game's MainScreen_DrawMinimap: its first instruction loads its literal at +0x24.
.text
.global _ZN7z3dmods4mm3d11minimapGameEPv
_ZN7z3dmods4mm3d11minimapGameEPv:
    ldr r1, =kMainScreenDrawMinimap + 0x24
    ldr r1, [r1]
    b kMainScreenDrawMinimap + 4
@ The game's TouchPanelReader_ReadLatest.
.text
.global _ZN7z3dmods4mm3d13readTouchGameEPvS1_
_ZN7z3dmods4mm3d13readTouchGameEPvS1_:
    push {r4, lr}
    b kTouchPanelReadLatest + 4
@ The game's FileSelectScreen_Init.
.text
.global _ZN7z3dmods4mm3d18fileSelectInitGameEPvS1_
_ZN7z3dmods4mm3d18fileSelectInitGameEPvS1_:
    push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kFileSelectScreenInit + 4
@ The game's LayoutDrawManager_DrawQueue.
.text
.global _ZN7z3dmods4mm3d18drawMenuLayoutGameEPvPKv
_ZN7z3dmods4mm3d18drawMenuLayoutGameEPvPKv:
    push {r4, r5, r6, lr}
    b kLayoutRendererDrawLayout + 4
.global _ZN7z3dmods4mm3d13drawQueueGameEPviS1_
_ZN7z3dmods4mm3d13drawQueueGameEPviS1_:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kLayoutDrawManagerDrawQueue + 4
@ The game's ItemScreen_IsReady and ItemScreen_Prepare.
.text
.global _ZN7z3dmods4mm3d19itemScreenReadyGameEPvS1_
_ZN7z3dmods4mm3d19itemScreenReadyGameEPvS1_:
    push {r4, lr}
    b kItemScreenIsReady + 4
.global _ZN7z3dmods4mm3d21prepareItemScreenGameEPvS1_
_ZN7z3dmods4mm3d21prepareItemScreenGameEPvS1_:
    push {r4, r5, r6, r7, r8, lr}
    b kItemScreenPrepare + 4
@ The game's ItemScreen_Update and ItemScreen_StepColumn.
.text
.global _ZN7z3dmods4mm3d20updateItemScreenGameEPvS1_
_ZN7z3dmods4mm3d20updateItemScreenGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kItemScreenUpdate + 4
.global _ZN7z3dmods4mm3d18stepItemColumnGameEPvS1_iii
_ZN7z3dmods4mm3d18stepItemColumnGameEPvS1_iii:
    push {r4, r5, r6, r7, r8, lr}
    b kItemScreenStepColumn + 4
@ The game's LayoutDrawManager_Draw and the screens' draws.
.text
.global _ZN7z3dmods4mm3d14drawLayoutGameEPvS1_ii
_ZN7z3dmods4mm3d14drawLayoutGameEPvS1_ii:
    push {r4, lr}
    b kLayoutDrawManagerDraw + 4
.global _ZN7z3dmods4mm3d21drawMessageWindowGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d21drawMessageWindowGameEPvS1_S1_S1_:
    push {r4, r5, r6, lr}
    b kMessageMgrDrawWindow + 4
.global _ZN7z3dmods4mm3d17drawMapScreenGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d17drawMapScreenGameEPvS1_S1_S1_:
    push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kMapScreenDraw + 4
.global _ZN7z3dmods4mm3d18drawItemScreenGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d18drawItemScreenGameEPvS1_S1_S1_:
    push {r4, r5, r6, r7, r8, lr}
    b kItemScreenDraw + 4
.global _ZN7z3dmods4mm3d18drawMaskScreenGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d18drawMaskScreenGameEPvS1_S1_S1_:
    push {r4, r5, r6, r7, r8, lr}
    b kMaskScreenDraw + 4
.global _ZN7z3dmods4mm3d19drawItemCursorsGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d19drawItemCursorsGameEPvS1_S1_S1_:
    push {r4, r5, r6, r7, r8, lr}
    b kItemScreenDrawCursor + 4
.global _ZN7z3dmods4mm3d22drawItemScreenBaseGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d22drawItemScreenBaseGameEPvS1_S1_S1_:
    push {r4, r5, r6, r7, r8, lr}
    b kItemScreenDrawBase + 4
.global _ZN7z3dmods4mm3d18drawGearScreenGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d18drawGearScreenGameEPvS1_S1_S1_:
    push {r4, lr}
    b kGearScreenDraw + 4
.global _ZN7z3dmods4mm3d21drawOcarinaScreenGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d21drawOcarinaScreenGameEPvS1_S1_S1_:
    push {r4, lr}
    b kOcarinaScreenDraw + 4
.global _ZN7z3dmods4mm3d19drawTitleScreenGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d19drawTitleScreenGameEPvS1_S1_S1_:
    push {r4, lr}
    b kTitleScreenDraw + 4
.global _ZN7z3dmods4mm3d24drawFileSelectScreenGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d24drawFileSelectScreenGameEPvS1_S1_S1_:
    push {r4, r5, r6, lr}
    b kFileSelectScreenDraw + 4
@ The game's draws of the choices a talk or a song asks for.
.text
.global _ZN7z3dmods4mm3d19drawPresentItemGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d19drawPresentItemGameEPvS1_S1_S1_:
    push {r4, r5, r6, lr}
    b kPresentItemDraw + 4
.global _ZN7z3dmods4mm3d19drawPresentMaskGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d19drawPresentMaskGameEPvS1_S1_S1_:
    push {r4, r5, r6, lr}
    b kPresentMaskDraw + 4
.global _ZN7z3dmods4mm3d20drawPresentPhotoGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d20drawPresentPhotoGameEPvS1_S1_S1_:
    push {r4, lr}
    b kPresentPhotoDraw + 4
.global _ZN7z3dmods4mm3d15drawLapTimeGameEPvS1_S1_S1_
_ZN7z3dmods4mm3d15drawLapTimeGameEPvS1_S1_S1_:
    push {r4, lr}
    b kLapTimeDraw + 4
@ The game's FileSelectScreen_UpdateStart.
.text
.global _ZN7z3dmods4mm3d13fileStartGameEPvS1_
_ZN7z3dmods4mm3d13fileStartGameEPvS1_:
    push {r4, r5, r6, r7, r8, lr}
    b kFileSelectScreenUpdateStart + 4
.ltorg
@ ItemScreen_ShowText's call of UiModel_Set: no model behind our pages (item_screens.cpp).
.section .patch.item_model, "ax", %progbits
    bl _ZN7z3dmods4mm3d13showItemModelEPvj
.section .expect.item_model, "", %progbits
    .word 0xEBFF8338 @ bl UiModel_Set
@ ItemScreen_IsReady and ItemScreen_Prepare overridden, Items' and Masks' both: play's still picture
@ is neither taken nor waited for with the room of pages before play itself (item_screens.cpp).
.section .patch.item_screen_ready, "ax", %progbits
    b _ZN7z3dmods4mm3d15itemScreenReadyEPvS1_
.section .expect.item_screen_ready, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.item_screen_prepare, "ax", %progbits
    b _ZN7z3dmods4mm3d17prepareItemScreenEPvS1_
.section .expect.item_screen_prepare, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
@ LayoutRenderer_DrawLayout overridden: the wall a layout stands on set before it is drawn
@ (menu_room.cpp).
.section .patch.draw_menu_layout, "ax", %progbits
    b _ZN7z3dmods4mm3d14drawMenuLayoutEPvPKv
.section .expect.draw_menu_layout, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ LayoutDrawManager_DrawQueue overridden: queue 1, which only Graph_DrawTopScreen draws, clipped
@ to the armed rects (top_touch_screen.cpp).
.section .patch.draw_queue, "ax", %progbits
    b _ZN7z3dmods4mm3d9drawQueueEPviS1_
.section .expect.draw_queue, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
@ QuadDrawManager_DrawQueue2 overridden: the first quads over the top screen's scene, the Map
@ screen's dark among them (top_touch_screen.cpp).
.section .patch.draw_quads, "ax", %progbits
    b _ZN7z3dmods4mm3d18drawQuadsOverSceneEPv
.section .expect.draw_quads, "", %progbits
    .word 0xE3A01002 @ mov r1, #2
@ LayoutDrawManager_Draw and the screens' draws overridden: each draw is the game's, and a layout
@ its screen holds goes to ours (layout_draws.cpp); MessageMgr_DrawWindow falls into the drawer
@ with the Telop, which stays the game's.
.section .patch.layout_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d10drawLayoutEPvS1_ii
.section .expect.layout_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.message_window_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d20drawMessageMgrWindowEPvS1_S1_S1_
.section .expect.message_window_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
.section .patch.map_screen_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d13drawMapScreenEPvS1_S1_S1_
.section .expect.map_screen_draw, "", %progbits
    .word 0xE92D4FF3 @ push {r0, r1, r4-r11, lr}
.section .patch.item_screen_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d14drawItemScreenEPvS1_S1_S1_
.section .expect.item_screen_draw, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.mask_screen_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d14drawMaskScreenEPvS1_S1_S1_
.section .expect.mask_screen_draw, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.item_cursor_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d15drawItemCursorsEPvS1_S1_S1_
.section .expect.item_cursor_draw, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.item_base_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d18drawItemScreenBaseEPvS1_S1_S1_
.section .expect.item_base_draw, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.gear_screen_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d14drawGearScreenEPvS1_S1_S1_
.section .expect.gear_screen_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.present_item_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d21drawPresentItemScreenEPvS1_S1_S1_
.section .expect.present_item_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
.section .patch.present_mask_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d21drawPresentMaskScreenEPvS1_S1_S1_
.section .expect.present_mask_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
.section .patch.present_photo_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d22drawPresentPhotoScreenEPvS1_S1_S1_
.section .expect.present_photo_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.lap_time_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d17drawLapTimeScreenEPvS1_S1_S1_
.section .expect.lap_time_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.ocarina_screen_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d17drawOcarinaScreenEPvS1_S1_S1_
.section .expect.ocarina_screen_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.title_screen_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d15drawTitleScreenEPvS1_S1_S1_
.section .expect.title_screen_draw, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.section .patch.file_select_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d20drawFileSelectScreenEPvS1_S1_S1_
.section .expect.file_select_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ ItemScreen_Update and ItemScreen_StepColumn overridden: Left and Right on the single-screen tabs
@ stop at the grid's last column (item_menu.cpp).
.section .patch.item_screen_update, "ax", %progbits
    b _ZN7z3dmods4mm3d16updateItemScreenEPvS1_
.section .expect.item_screen_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
.section .patch.item_step_column, "ax", %progbits
    b _ZN7z3dmods4mm3d14stepItemColumnEPvS1_iii
.section .expect.item_step_column, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
@ TouchPanelReader_ReadLatest overridden, Input_ReadTouch's read of the stylus (top_touch_screen.cpp).
.section .patch.read_touch, "ax", %progbits
    b _ZN7z3dmods4mm3d9readTouchEPvS1_
.section .expect.read_touch, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ FileSelectScreen_UpdateStart and FileSelectScreen_Init overridden: the Start page
@ (file_start_page.cpp).
.section .patch.file_start_update, "ax", %progbits
    b _ZN7z3dmods4mm3d15updateFileStartEPvS1_
.section .expect.file_start_update, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.section .patch.file_select_init, "ax", %progbits
    b _ZN7z3dmods4mm3d14initFileSelectEPvS1_
.section .expect.file_select_init, "", %progbits
    .word 0xE92D4FF3 @ push {r0, r1, r4-r11, lr}
@ OptionsScreen_Update overridden: it hands over to the app's options (options_handoff.cpp).
.section .patch.options_update, "ax", %progbits
    b _ZN7z3dmods4mm3d13updateOptionsEPvS1_
.section .expect.options_update, "", %progbits
    .word 0xE92D43F0 @ push {r4-r9, lr}
@ ScheduleScreen_Update overridden (notebook_screen.cpp).
.section .patch.schedule_update, "ax", %progbits
    b _ZN7z3dmods4mm3d20updateScheduleScreenEPvS1_
.section .expect.schedule_update, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
@ ScheduleScreen_Draw's first instruction: the notebook's draw (notebook_screen.cpp).
.section .patch.schedule_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d18drawScheduleScreenEPvS1_
.section .expect.schedule_draw, "", %progbits
    .word 0xE92D4070 @ push {r4-r6, lr}
@ PadReader_Read overridden: ZL, ZR and Select in play (pad_commands.cpp).
.section .patch.pad_read, "ax", %progbits
    b _ZN7z3dmods4mm3d7readPadEPvS1_
.section .expect.pad_read, "", %progbits
    .word 0xE92D4070 @ push {r4, r5, r6, lr}
.text
.global _ZN7z3dmods4mm3d11readPadGameEPvS1_
_ZN7z3dmods4mm3d11readPadGameEPvS1_:
    push {r4, r5, r6, lr}
    b kPadReaderRead + 4
@ MainScreen_Update overridden: the pad's command for a touch button first (pad_commands.cpp).
.section .patch.main_screen_update, "ax", %progbits
    b _ZN7z3dmods4mm3d16updateMainScreenEPvS1_
.section .expect.main_screen_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d20updateMainScreenGameEPvS1_
_ZN7z3dmods4mm3d20updateMainScreenGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kMainScreenUpdate + 4
@ Player_TryFastSwim and Player_ActionFastSwim overridden: A alone, no magic (zora_swim.cpp).
.section .patch.try_fast_swim, "ax", %progbits
    b _ZN7z3dmods4mm3d11tryFastSwimEPvS1_i
.section .expect.try_fast_swim, "", %progbits
    .word 0xE92D5FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
.text
.global _ZN7z3dmods4mm3d15tryFastSwimGameEPvS1_i
_ZN7z3dmods4mm3d15tryFastSwimGameEPvS1_i:
    push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b kPlayerTryFastSwim + 4
.section .patch.fast_swim, "ax", %progbits
    b _ZN7z3dmods4mm3d8fastSwimEPvS1_
.section .expect.fast_swim, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d12fastSwimGameEPvS1_
_ZN7z3dmods4mm3d12fastSwimGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayerActionFastSwim + 4
@ Player_AutoJump overridden: Deku Link's hops keep their speed (deku_hops.cpp).
.section .patch.auto_jump, "ax", %progbits
    b _ZN7z3dmods4mm3d8autoJumpEPvS1_j
.section .expect.auto_jump, "", %progbits
    .word 0xE92D47F0 @ push {r4, r5, r6, r7, r8, r9, r10, lr}
.text
.global _ZN7z3dmods4mm3d12autoJumpGameEPvS1_j
_ZN7z3dmods4mm3d12autoJumpGameEPvS1_j:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kPlayerAutoJump + 4
@ Message_UpdateOcarina overridden: fewer songs played back (song_replays.cpp).
.section .patch.update_ocarina, "ax", %progbits
    b _ZN7z3dmods4mm3d13updateOcarinaEPv
.section .expect.update_ocarina, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
.text
.global _ZN7z3dmods4mm3d17updateOcarinaGameEPv
_ZN7z3dmods4mm3d17updateOcarinaGameEPv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kMessageUpdateOcarina + 4
@ Pad_SelectAsStart overridden: in play Select is its own button (pad_commands.cpp).
.section .patch.select_as_start, "ax", %progbits
    b _ZN7z3dmods4mm3d13selectAsStartEPv
.section .expect.select_as_start, "", %progbits
    .word 0xE2802010 @ add r2, r0, #16
.text
.global _ZN7z3dmods4mm3d17selectAsStartGameEPv
_ZN7z3dmods4mm3d17selectAsStartGameEPv:
    add r2, r0, #16
    b kPadSelectAsStart + 4
@ Boss01_Init overridden: his health (boss_changes.cpp).
.section .patch.odolwa_init, "ax", %progbits
    b _ZN7z3dmods4mm3d10initOdolwaEPvS1_
.section .expect.odolwa_init, "", %progbits
    .word 0xE92D5FF3 @ push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
.text
.global _ZN7z3dmods4mm3d14initOdolwaGameEPvS1_
_ZN7z3dmods4mm3d14initOdolwaGameEPvS1_:
    push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b kBoss01Init + 4
@ Boss01_Guard overridden: the guard ends (boss_changes.cpp).
.section .patch.odolwa_guard, "ax", %progbits
    b _ZN7z3dmods4mm3d11guardOdolwaEPvS1_
.section .expect.odolwa_guard, "", %progbits
    .word 0xE92D47F0 @ push {r4, r5, r6, r7, r8, r9, r10, lr}
.text
.global _ZN7z3dmods4mm3d15guardOdolwaGameEPvS1_
_ZN7z3dmods4mm3d15guardOdolwaGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kBoss01Guard + 4
@ BossHakugin_Init overridden: his health (boss_changes.cpp).
.section .patch.goht_init, "ax", %progbits
    b _ZN7z3dmods4mm3d8initGohtEPvS1_
.section .expect.goht_init, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d12initGohtGameEPvS1_
_ZN7z3dmods4mm3d12initGohtGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBossHakuginInit + 4
@ Boss03_Init overridden: his health (boss_changes.cpp).
.section .patch.gyorg_init, "ax", %progbits
    b _ZN7z3dmods4mm3d9initGyorgEPvS1_
.section .expect.gyorg_init, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d13initGyorgGameEPvS1_
_ZN7z3dmods4mm3d13initGyorgGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss03Init + 4
@ Boss03_SecondPhaseScene overridden: his health in it (boss_changes.cpp).
.section .patch.gyorg_second, "ax", %progbits
    b _ZN7z3dmods4mm3d21startGyorgSecondPhaseEPvS1_
.section .expect.gyorg_second, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d25startGyorgSecondPhaseGameEPvS1_
_ZN7z3dmods4mm3d25startGyorgSecondPhaseGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss03SecondPhaseScene + 4
@ Boss02_Step overridden: hits kept, two stuns (boss_changes.cpp).
.section .patch.twinmold_step, "ax", %progbits
    b _ZN7z3dmods4mm3d12stepTwinmoldEPvS1_
.section .expect.twinmold_step, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d16stepTwinmoldGameEPvS1_
_ZN7z3dmods4mm3d16stepTwinmoldGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss02Step + 4
@ Boss02_WaitObjects overridden: the object looked up again (boss_waits.cpp).
.section .patch.twinmold_objects, "ax", %progbits
    b _ZN7z3dmods4mm3d19waitTwinmoldObjectsEPvS1_
.section .expect.twinmold_objects, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d23waitTwinmoldObjectsGameEPvS1_
_ZN7z3dmods4mm3d23waitTwinmoldObjectsGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss02WaitObjects + 4
@ Boss02_IntroScene overridden: Link set down (boss_waits.cpp).
.section .patch.twinmold_intro, "ax", %progbits
    b _ZN7z3dmods4mm3d17playTwinmoldIntroEPvS1_
.section .expect.twinmold_intro, "", %progbits
    .word 0xE92D4FF3 @ push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d21playTwinmoldIntroGameEPvS1_
_ZN7z3dmods4mm3d21playTwinmoldIntroGameEPvS1_:
    push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss02IntroScene + 4
@ Boss03_CheckHits overridden: none in the stun's scene (boss_waits.cpp).
.section .patch.gyorg_hits, "ax", %progbits
    b _ZN7z3dmods4mm3d14checkGyorgHitsEPvS1_
.section .expect.gyorg_hits, "", %progbits
    .word 0xE92D4FF3 @ push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d18checkGyorgHitsGameEPvS1_
_ZN7z3dmods4mm3d18checkGyorgHitsGameEPvS1_:
    push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss03CheckHits + 4
@ Boss03_StunnedAtSurface overridden: lasts its scene (boss_waits.cpp).
.section .patch.gyorg_stun, "ax", %progbits
    b _ZN7z3dmods4mm3d9stunGyorgEPvS1_
.section .expect.gyorg_stun, "", %progbits
    .word 0xE92D4FF3 @ push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d13stunGyorgGameEPvS1_
_ZN7z3dmods4mm3d13stunGyorgGameEPvS1_:
    push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss03StunnedAtSurface + 4
@ Boss03_Update overridden: no state for good (boss_waits.cpp).
.section .patch.gyorg_update, "ax", %progbits
    b _ZN7z3dmods4mm3d11updateGyorgEPvS1_
.section .expect.gyorg_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d15updateGyorgGameEPvS1_
_ZN7z3dmods4mm3d15updateGyorgGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kBoss03Update + 4
@ EnBombers_Idle overridden: he does not run up to Link (interruptions.cpp).
.section .patch.bomber_idle, "ax", %progbits
    b _ZN7z3dmods4mm3d14idleBomberStepEPvS1_
.section .expect.bomber_idle, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d18idleBomberStepGameEPvS1_
_ZN7z3dmods4mm3d18idleBomberStepGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kEnBombersIdle + 4
@ EnBombers_PickHint overridden: what he has to tell all the same (interruptions.cpp).
.section .patch.bomber_hint, "ax", %progbits
    b _ZN7z3dmods4mm3d14pickBomberHintEPvPKv
.section .expect.bomber_hint, "", %progbits
    .word 0xE92D5FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
.text
.global _ZN7z3dmods4mm3d18pickBomberHintGameEPvPKv
_ZN7z3dmods4mm3d18pickBomberHintGameEPvPKv:
    push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b kEnBombersPickHint + 4
@ HintStone_Update overridden: quiet in scenes (interruptions.cpp).
.section .patch.hint_stone, "ax", %progbits
    b _ZN7z3dmods4mm3d15updateHintStoneEPvS1_
.section .expect.hint_stone, "", %progbits
    .word 0xE92D4070 @ push {r4, r5, r6, lr}
.text
.global _ZN7z3dmods4mm3d19updateHintStoneGameEPvS1_
_ZN7z3dmods4mm3d19updateHintStoneGameEPvS1_:
    push {r4, r5, r6, lr}
    b kHintStoneUpdate + 4
@ EnArrow_HitWater overridden: ice floes on any water (n64_rules.cpp).
.section .patch.arrow_water, "ax", %progbits
    b _ZN7z3dmods4mm3d8hitWaterEPvS1_
.section .expect.arrow_water, "", %progbits
    .word 0xE92D40F0 @ push {r4, r5, r6, r7, lr}
.text
.global _ZN7z3dmods4mm3d12hitWaterGameEPvS1_
_ZN7z3dmods4mm3d12hitWaterGameEPvS1_:
    push {r4, r5, r6, r7, lr}
    b kEnArrowHitWater + 4
@ BgF40Block_Update overridden: one speed both ways (n64_rules.cpp).
.section .patch.tower_block, "ax", %progbits
    b _ZN7z3dmods4mm3d16updateTowerBlockEPvS1_
.section .expect.tower_block, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.text
.global _ZN7z3dmods4mm3d20updateTowerBlockGameEPvS1_
_ZN7z3dmods4mm3d20updateTowerBlockGameEPvS1_:
    push {r4, lr}
    b kBgF40BlockUpdate + 4
@ ObjWarpstone_ClosedIdle overridden: opened by a hit (n64_rules.cpp).
.section .patch.owl_idle, "ax", %progbits
    b _ZN7z3dmods4mm3d13idleOwlStatueEPvS1_
.section .expect.owl_idle, "", %progbits
    .word 0xE1D021FC @ ldrsh r2, [r0, #28]
.text
.global _ZN7z3dmods4mm3d17idleOwlStatueGameEPvS1_
_ZN7z3dmods4mm3d17idleOwlStatueGameEPvS1_:
    ldrsh r2, [r0, #28]
    b kObjWarpstoneClosedIdle + 4
@ ObjRaillift_WaitForPlayer overridden: it does not wait (n64_rules.cpp).
.section .patch.lift_wait, "ax", %progbits
    b _ZN7z3dmods4mm3d7runLiftEPv
.section .expect.lift_wait, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
@ Player_StepGetItem overridden: the fourth heart piece's fanfare (n64_rules.cpp).
.section .patch.get_item, "ax", %progbits
    b _ZN7z3dmods4mm3d11stepGetItemEPvS1_
.section .expect.get_item, "", %progbits
    .word 0xE92D47F0 @ push {r4, r5, r6, r7, r8, r9, r10, lr}
.text
.global _ZN7z3dmods4mm3d15stepGetItemGameEPvS1_
_ZN7z3dmods4mm3d15stepGetItemGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kPlayerStepGetItem + 4
@ Camera_ChangeMode overridden: the free camera over some modes (mouse_camera.cpp).
.section .patch.camera_mode, "ax", %progbits
    b _ZN7z3dmods4mm3d16changeCameraModeEPvj
.section .expect.camera_mode, "", %progbits
    .word 0xE3A02000 @ mov r2, #0
.text
.global _ZN7z3dmods4mm3d20changeCameraModeGameEPvj
_ZN7z3dmods4mm3d20changeCameraModeGameEPvj:
    mov r2, #0
    b kCameraChangeMode + 4
@ UiScreenContext_StepChange overridden: the menus' step after it (pause_menu.cpp).
.section .patch.screens_step, "ax", %progbits
    b _ZN7z3dmods4mm3d11stepScreensEPv
.section .expect.screens_step, "", %progbits
    .word 0xE92D4070 @ push {r4, r5, r6, lr}
.text
.global _ZN7z3dmods4mm3d15stepScreensGameEPv
_ZN7z3dmods4mm3d15stepScreensGameEPv:
    push {r4, r5, r6, lr}
    b kUiScreensStep + 4
@ Player_ActionElegy overridden: the statue at once (elegy_statue.cpp).
.section .patch.elegy, "ax", %progbits
    b _ZN7z3dmods4mm3d9playElegyEPvS1_
.section .expect.elegy, "", %progbits
    .word 0xE1A02001 @ mov r2, r1
.text
.global _ZN7z3dmods4mm3d13playElegyGameEPvS1_
_ZN7z3dmods4mm3d13playElegyGameEPvS1_:
    mov r2, r1
    b kPlayerActionElegy + 4
@ Player_ActionGoronRoll overridden: ends with A let go (goron_roll.cpp).
.section .patch.goron_roll, "ax", %progbits
    b _ZN7z3dmods4mm3d9rollGoronEPvS1_
.section .expect.goron_roll, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d13rollGoronGameEPvS1_
_ZN7z3dmods4mm3d13rollGoronGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayerActionGoronRoll + 4
@ EnBsb_Chase overridden: his speed (n64_rules.cpp).
.section .patch.keeta_chase, "ax", %progbits
    b _ZN7z3dmods4mm3d10chaseKeetaEPvS1_
.section .expect.keeta_chase, "", %progbits
    .word 0xE92D43F0 @ push {r4, r5, r6, r7, r8, r9, lr}
.text
.global _ZN7z3dmods4mm3d14chaseKeetaGameEPvS1_
_ZN7z3dmods4mm3d14chaseKeetaGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, lr}
    b kEnBsbChase + 4
@ EnDoor_Idle overridden: the school lets Link out (n64_rules.cpp).
.section .patch.door_idle, "ax", %progbits
    b _ZN7z3dmods4mm3d8idleDoorEPvS1_
.section .expect.door_idle, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d12idleDoorGameEPvS1_
_ZN7z3dmods4mm3d12idleDoorGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kEnDoorIdle + 4
@ EnSeaIcepoint_Draw overridden: no sparkles (n64_rules.cpp).
.section .patch.ice_point, "ax", %progbits
    b _ZN7z3dmods4mm3d12drawIcePointEPvS1_
.section .expect.ice_point, "", %progbits
    .word 0xE92D4030 @ push {r4, r5, lr}
@ BgCheck_Allocate overridden: the ground between Clock Town's sections (town_ground.cpp).
.section .patch.collision, "ax", %progbits
    b _ZN7z3dmods4mm3d17allocateCollisionEPvS1_S1_
.section .expect.collision, "", %progbits
    .word 0xE92D5FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
.text
.global _ZN7z3dmods4mm3d21allocateCollisionGameEPvS1_S1_
_ZN7z3dmods4mm3d21allocateCollisionGameEPvS1_S1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
    b kBgCheckAllocate + 4
@ Play_Destroy overridden: a room still coming in goes with the scene (town_rooms.cpp).
.section .patch.play_destroy, "ax", %progbits
    b _ZN7z3dmods4mm3d11destroyPlayEPv
.section .expect.play_destroy, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.text
.global _ZN7z3dmods4mm3d15destroyPlayGameEPv
_ZN7z3dmods4mm3d15destroyPlayGameEPv:
    push {r4, r5, r6, r7, r8, lr}
    b kPlayDestroy + 4
@ Player_HandleExits overridden: Clock Town's passages (town_walk.cpp).
.section .patch.player_exits, "ax", %progbits
    b _ZN7z3dmods4mm3d17playerHandleExitsEPvS1_S1_i
.section .expect.player_exits, "", %progbits
    .word 0xE92D4FFF @ push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d21playerHandleExitsGameEPvS1_S1_i
_ZN7z3dmods4mm3d21playerHandleExitsGameEPvS1_S1_i:
    push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayerHandleExits + 4
@ Actor_Draw overridden: who comes up in Clock Town's next section fades in (town_fade.cpp).
.section .patch.actor_draw, "ax", %progbits
    b _ZN7z3dmods4mm3d9drawActorEPvS1_
.section .expect.actor_draw, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d13drawActorGameEPvS1_
_ZN7z3dmods4mm3d13drawActorGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kActorDrawOne + 4
@ The blending a material is drawn with (town_fade.cpp), where MaterialDraw_Apply and MaterialQueue_Apply hand it over: r1 is
@ it, r2 the command buffer that goes to r0, r4 the drawer, r6 and r10 whether the material blends by itself.
.section .patch.material_draw_blend, "ax", %progbits
    bl material_draw_blend
.section .expect.material_draw_blend, "", %progbits
    .word 0xE1A00002 @ mov r0, r2
.section .patch.material_queue_blend, "ax", %progbits
    bl material_queue_blend
.section .expect.material_queue_blend, "", %progbits
    .word 0xE1A00002 @ mov r0, r2
.text
material_draw_blend:
    mov r0, r6
    b material_blend
material_queue_blend:
    mov r0, r10
material_blend:
    push {r2, lr}
    mov r2, r4
    bl _ZN7z3dmods4mm3d13materialBlendEbPKvS2_
    mov r1, r0
    pop {r0, pc}
@ SurfaceType_GetConveyorSpeed overridden: Clock Town's passages push no one (town_walk.cpp).
.section .patch.floor_push, "ax", %progbits
    b _ZN7z3dmods4mm3d9floorPushEPvS1_i
.section .expect.floor_push, "", %progbits
    .word 0xE3A03001 @ mov r3, #1
.text
.global _ZN7z3dmods4mm3d13floorPushGameEPvS1_i
_ZN7z3dmods4mm3d13floorPushGameEPvS1_i:
    mov r3, #1
    b kSurfaceConveyorSpeed + 4
@ Player_SetAction overridden: the sword left out (sword_glitch.cpp).
.section .patch.player_action, "ax", %progbits
    b _ZN7z3dmods4mm3d15setPlayerActionEPvS1_jj
.section .expect.player_action, "", %progbits
    .word 0xE92D4FFF @ push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
.global _ZN7z3dmods4mm3d19setPlayerActionGameEPvS1_jj
_ZN7z3dmods4mm3d19setPlayerActionGameEPvS1_jj:
    push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayerSetAction + 4
@ Sound_SetOutputMode overridden: the console's setting (sound.cpp).
.section .patch.sound_mode, "ax", %progbits
    b _ZN7z3dmods4mm3d14setSoundOutputEPvj
.section .expect.sound_mode, "", %progbits
    .word 0xE92D41F0 @ push {r4, r5, r6, r7, r8, lr}
.text
.global _ZN7z3dmods4mm3d18setSoundOutputGameEPvj
_ZN7z3dmods4mm3d18setSoundOutputGameEPvj:
    push {r4, r5, r6, r7, r8, lr}
    b kSoundSetOutputMode + 4
@ gEntrancePlaceTexts: file select's name for the grottos and the Great Fairy's Fountain, where the game itself never saves
@ and had the numbers of other messages. Two scenes' to a word.
.section .patch.place_grotto, "ax", %progbits
    .hword 0x1A0, 0x1A0 @ "?", the game's for a place without a name
.section .expect.place_grotto, "", %progbits
    .hword 0x00A, 0x1A0
.section .patch.place_fountain, "ax", %progbits
    .hword 0x135, 0x115 @ "Pinnacle Rock", "Fairy's Fountain"
.section .expect.place_fountain, "", %progbits
    .hword 0x135, 0x023
@ FileSelectScreen_AskName overridden, and its call of the console's keyboard: a new file's name asked of the app
@ (asked_name.cpp).
.section .patch.ask_name, "ax", %progbits
    b _ZN7z3dmods4mm3d7askNameEPvS1_
.section .expect.ask_name, "", %progbits
    .word 0xE92D47F0 @ push {r4, r5, r6, r7, r8, r9, r10, lr}
.section .patch.name_keyboard, "ax", %progbits
    bl name_keyboard
.section .expect.name_keyboard, "", %progbits
    .word 0xEB005BFD @ bl FUN_005d000c
.text
.global _ZN7z3dmods4mm3d11askNameGameEPvS1_
_ZN7z3dmods4mm3d11askNameGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kFileSelectScreenAskName + 4
name_keyboard:
    push {r0, r1, r2, r3, r4, lr}
    bl answerName
    cmp r0, #0
    pop {r0, r1, r2, r3, r4, lr}
    beq kSwkbdLaunch
    bx lr
@ TextElement_AddGlyph, observed: the message window's letters as it lays them out (text_answer.cpp).
.section .patch.text_letter, "ax", %progbits
    b text_letter
.section .expect.text_letter, "", %progbits
    .word 0xE92D4FF0 @ push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.text
text_letter:
    push {r0, r1, r2, r3, r12, lr}
    vpush {d0}
    mov r2, r3
    ldr r3, [sp, #32]
    bl noteLetter
    vpop {d0}
    pop {r0, r1, r2, r3, r12, lr}
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kTextElementAddGlyph + 4
@ MapScreen_UpdateSoaring, as it takes a touch's column, of the touch screen's 320, across the top
@ screen's 400 (map_screen.cpp soarColumn); s16 is the column, s18 the row, s19 what it goes on with.
.section .patch.soar_column, "ax", %progbits
    bl soar_column
.section .expect.soar_column, "", %progbits
    .word 0xEE689A00 @ vmul.f32 s19, s16, s0
.text
soar_column:
    push {r0-r3, ip, lr}
    vmov r0, s16
    bl soarColumn
    vmov s19, r0
    pop {r0-r3, ip, pc}
@ MapScreen_UpdateSoaring, as it compares the statue nearest to a touch with the chosen one
@ (map_screen.cpp soarTouched); r4 is the screen, r5 the nearest, s17 the square of the way to it,
@ 60 on the stack whether the screen is touched.
.section .patch.soar_touched, "ax", %progbits
    bl soar_touched
.section .expect.soar_touched, "", %progbits
    .word 0xE5D4074F @ ldrb r0, [r4, #0x74f]
.text
soar_touched:
    ldr r2, [sp, #60]
    push {r4, lr}
    mov r0, r4
    mov r1, r5
    vmov r3, s17
    bl soarTouched
    pop {r4, pc}
@ The end of MessageWindow_Update, where its text is told how many letters to draw: fewer on touch
@ (text_answer.cpp); r0 is how many are printed, r1 the text, r4 the window,
@ and s0 the step its animations take next.
.section .patch.letters_shown, "ax", %progbits
    bl letters_shown
.section .expect.letters_shown, "", %progbits
    .word 0xE5810308 @ str r0, [r1, #0x308]
.text
letters_shown:
    push {r1, r2, r3, lr}
    vpush {s0, s1}
    mov r2, r0
    mov r0, r4
    bl showLetters
    vpop {s0, s1}
    pop {r1, r2, r3, pc}
@ Player_Update's fade of the height he is drawn from where he stands (step_glide.cpp); r0 is the
@ height, s0 is 0, s1 the game's speed, r4 the actor: Link, or Kafei, whom it updates too.
.section .patch.step_height, "ax", %progbits
    bl step_height
.section .expect.step_height, "", %progbits
    .word 0xEB00A242 @ bl Math_StepToF
.text
step_height:
    ldrh r1, [r4] @ Actor.id, ACTOR_PLAYER is 0
    cmp r1, #0
    bne kMathStepToF
    vmov r1, s1
    b _ZN7z3dmods4mm3d14fadeStepHeightEPff
@ EnTest4_Init's read of its scenes' id (day_scenes.cpp); r0 is the actor.
.section .patch.day_scenes, "ax", %progbits
    bl _ZN7z3dmods4mm3d10daySceneIdEPKv
.section .expect.day_scenes, "", %progbits
    .word 0xE1D003D8 @ ldrsb r0, [r0, #0x38]
.text
@ Player_TryTatl, what the action button does when nothing else took it: overridden
@ (action_word.cpp).
.section .patch.tatl_button, "ax", %progbits
    b _ZN7z3dmods4mm3d10tatlButtonEPvS1_
.section .expect.tatl_button, "", %progbits
    .word 0xE92D41F0 @ push {r4-r8, lr}
.text
.global _ZN7z3dmods4mm3d14tatlButtonGameEPvS1_
_ZN7z3dmods4mm3d14tatlButtonGameEPvS1_:
    push {r4, r5, r6, r7, r8, lr}
    b kPlayerTryTatl + 4
@ The Great Fairy's Mask's hair: its step and its bones' placing overridden (mask_hair.cpp).
.section .patch.fairy_hair, "ax", %progbits
    b fairyHair
.section .expect.fairy_hair, "", %progbits
    .word 0xE92D4FF7 @ push {r0-r2, r4-r11, lr}
.section .patch.fairy_hair_bone, "ax", %progbits
    b fairyHairBone
.section .expect.fairy_hair_bone, "", %progbits
    .word 0xE92D4010 @ push {r4, lr}
.text
@ Player_ActionFormChange overridden (form_change.cpp).
.section .patch.form_change, "ax", %progbits
    b _ZN7z3dmods4mm3d15formChangeStartEPvS1_
.section .expect.form_change, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
.text
.global _ZN7z3dmods4mm3d19formChangeStartGameEPvS1_
_ZN7z3dmods4mm3d19formChangeStartGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayerActionFormChange + 4
@ Player_ActionFormChangeEnd overridden (form_change.cpp).
.section .patch.form_change_end, "ax", %progbits
    b _ZN7z3dmods4mm3d13formChangeEndEPvS1_
.section .expect.form_change_end, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
.text
.global _ZN7z3dmods4mm3d17formChangeEndGameEPvS1_
_ZN7z3dmods4mm3d17formChangeEndGameEPvS1_:
    push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    b kPlayerActionFormChangeEnd + 4
