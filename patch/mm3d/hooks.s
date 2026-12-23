.syntax unified
.arm
@ Addresses are in Project Restoration's code layout (v1.0), which its v110 patch produces.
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
@ Play_Update overridden, every frame of a play state, a touch screen up or not: our per-frame
@ features, then the game's (play_update.cpp).
.section .patch.play_update, "ax", %progbits
    b _ZN7z3dmods4mm3d10updatePlayEPv
.section .expect.play_update, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Game_Loop's load of the active screen before its update, after the pad is filled; r4 is the
@ screen context.
.section .patch.screen_update, "ax", %progbits
    b screen_update
.section .expect.screen_update, "", %progbits
    .word 0xE5940008 @ ldr r0, [r4, #8]
@ Camera_Follow's first instruction, the camera the C-stick turns; r0 is the camera.
.section .patch.camera_follow, "ax", %progbits
    b _ZN7z3dmods4mm3d12followCameraEPv
.section .expect.camera_follow, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
@ Player_Update's store of the Deku Flower's camera over the free camera (decomp docs/camera.md "The
@ mode the player asks for"): without it the flower's is the camera until the stick or the mouse
@ turns, as in the other states.
.section .patch.flower_camera, "ax", %progbits
    nop
.section .expect.flower_camera, "", %progbits
    .word 0xE58DA018 @ str r10, [sp, #0x18]
@ Input_CStickNeutral's first instruction; r0 is the play state's input.
.section .patch.cstick_neutral, "ax", %progbits
    b cstick_neutral
.section .expect.cstick_neutral, "", %progbits
    .word 0xE2800058 @ add r0, r0, #0x58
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
screen_update:
    push {r0-r3, r12, lr}
    bl _ZN7z3dmods4mm3d14updateMenuTabsEv
    pop {r0-r3, r12, lr}
    ldr r0, [r4, #8]
    b screen_update_resume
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
.global _ZN7z3dmods4mm3d13drawQueueGameEPviS1_
_ZN7z3dmods4mm3d13drawQueueGameEPviS1_:
    push {r4, r5, r6, r7, r8, r9, r10, lr}
    b kLayoutDrawManagerDrawQueue + 4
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
@ LayoutDrawManager_DrawQueue overridden: queue 1, which only Graph_DrawTopScreen draws, clipped
@ to the armed rects (top_touch_screen.cpp).
.section .patch.draw_queue, "ax", %progbits
    b _ZN7z3dmods4mm3d9drawQueueEPviS1_
.section .expect.draw_queue, "", %progbits
    .word 0xE92D47F0 @ push {r4-r10, lr}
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
