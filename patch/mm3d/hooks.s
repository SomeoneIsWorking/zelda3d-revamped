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
    b camera_follow
.section .expect.camera_follow, "", %progbits
    .word 0xE92D4FF0 @ push {r4-r11, lr}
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
camera_follow:
    push {r0-r3, r12, lr}
    vpush {d0-d7}
    bl _ZN7z3dmods4mm3d17turnCameraByMouseEPv
    vpop {d0-d7}
    pop {r0-r3, r12, lr}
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
@ MessageMgr_DrawWindow's queueing of play's message box, which the item screens place
@ (item_screens.cpp).
.section .patch.message_window, "ax", %progbits
    bl _ZN7z3dmods4mm3d17drawMessageWindowEPvS1_ii
.section .expect.message_window, "", %progbits
    .word 0xEB000006 @ bl 0x17EC58
@ MapScreen_Draw's queueing of its touch page and of the top screen's info (map_screen.cpp).
.section .patch.map_page, "ax", %progbits
    bl _ZN7z3dmods4mm3d11drawMapPageEPvS1_ii
.section .expect.map_page, "", %progbits
    .word 0xEBEF9FEF @ bl 0x17EC58
.section .patch.map_info, "ax", %progbits
    bl _ZN7z3dmods4mm3d11drawMapInfoEPvS1_ii
.section .expect.map_info, "", %progbits
    .word 0xEBEF9FD2 @ bl 0x17EC58
@ The Items and Masks screens' queueing of their touch layouts: each screen's page and cells, and
@ ItemScreen_DrawCursor's cursors (item_screens.cpp).
.section .patch.items_page, "ax", %progbits
    bl _ZN7z3dmods4mm3d13drawItemsPageEPvS1_ii
.section .expect.items_page, "", %progbits
    .word 0xEBEF8213 @ bl 0x17EC58
.section .patch.items_cell, "ax", %progbits
    bl _ZN7z3dmods4mm3d12drawItemCellEPvS1_ii
.section .expect.items_cell, "", %progbits
    .word 0xEBEF81E5 @ bl 0x17EC58
.section .patch.masks_page, "ax", %progbits
    bl _ZN7z3dmods4mm3d13drawMasksPageEPvS1_ii
.section .expect.masks_page, "", %progbits
    .word 0xEBEF7D95 @ bl 0x17EC58
.section .patch.masks_cell, "ax", %progbits
    bl _ZN7z3dmods4mm3d12drawItemCellEPvS1_ii
.section .expect.masks_cell, "", %progbits
    .word 0xEBEF7D65 @ bl 0x17EC58
.section .patch.item_cursor, "ax", %progbits
    bl _ZN7z3dmods4mm3d14drawItemCursorEPvS1_ii
.section .expect.item_cursor, "", %progbits
    .word 0xEBEF748C @ bl 0x17EC58
@ GearScreen_Draw's queueing of its page and its cursor (gear_screen.cpp).
.section .patch.gear_page, "ax", %progbits
    bl _ZN7z3dmods4mm3d12drawGearPageEPvS1_ii
.section .expect.gear_page, "", %progbits
    .word 0xEBEF6330 @ bl 0x17EC58
.section .patch.gear_cursor, "ax", %progbits
    bl _ZN7z3dmods4mm3d14drawGearCursorEPvS1_ii
.section .expect.gear_cursor, "", %progbits
    .word 0xEBEF6328 @ bl 0x17EC58
@ OcarinaScreen_Draw's queueing of its pages and the song list's cursor, two of them tail calls
@ (ocarina_screen.cpp).
.section .patch.ocarina_play, "ax", %progbits
    b _ZN7z3dmods4mm3d15drawOcarinaPlayEPvS1_ii
.section .expect.ocarina_play, "", %progbits
    .word 0xEAEF5DCC @ b 0x17EC58
.section .patch.ocarina_list, "ax", %progbits
    bl _ZN7z3dmods4mm3d15drawOcarinaListEPvS1_ii
.section .expect.ocarina_list, "", %progbits
    .word 0xEBEF5DC4 @ bl 0x17EC58
.section .patch.ocarina_cursor, "ax", %progbits
    b _ZN7z3dmods4mm3d17drawOcarinaCursorEPvS1_ii
.section .expect.ocarina_cursor, "", %progbits
    .word 0xEAEF5DB1 @ b 0x17EC58
@ TitleScreen_Draw's tail call queueing PRESS START.
.section .patch.title_press_start, "ax", %progbits
    b _ZN7z3dmods4mm3d19drawTitlePressStartEPvS1_ii
.section .expect.title_press_start, "", %progbits
    .word 0xEAEF5A8D @ b 0x17EC58
@ FileSelectScreen_Draw's queueing of the file's details (the Start page's plate), of its title bar,
@ which the list replaces, of the list, and of its prompts (a tail call).
.section .patch.file_details, "ax", %progbits
    bl _ZN7z3dmods4mm3d15drawFileDetailsEPvS1_ii
.section .expect.file_details, "", %progbits
    .word 0xEBEF12C9 @ bl 0x17EC58
.section .patch.file_title_bar, "ax", %progbits
    nop
.section .expect.file_title_bar, "", %progbits
    .word 0xEBEF12C1 @ bl 0x17EC58
.section .patch.file_list, "ax", %progbits
    bl _ZN7z3dmods4mm3d12drawFileListEPvS1_ii
.section .expect.file_list, "", %progbits
    .word 0xEBEF129F @ bl 0x17EC58
.section .patch.file_dialogs, "ax", %progbits
    b _ZN7z3dmods4mm3d15drawFileDialogsEPvS1_ii
.section .expect.file_dialogs, "", %progbits
    .word 0xEAEF1296 @ b 0x17EC58
@ ItemScreen_DrawBase's queueing of unk_68, unk_70, the column's icons and the held ones
@ (item_screens.cpp).
.section .patch.item_base_68, "ax", %progbits
    bl _ZN7z3dmods4mm3d12drawItemBaseEPvS1_ii
.section .expect.item_base_68, "", %progbits
    .word 0xEBEEF2AB @ bl 0x17EC58
.section .patch.item_base_70, "ax", %progbits
    bl _ZN7z3dmods4mm3d12drawItemBaseEPvS1_ii
.section .expect.item_base_70, "", %progbits
    .word 0xEBEEF2A3 @ bl 0x17EC58
.section .patch.item_base_icon, "ax", %progbits
    bl _ZN7z3dmods4mm3d18skipItemButtonIconEPvS1_ii
.section .expect.item_base_icon, "", %progbits
    .word 0xEBEEF275 @ bl 0x17EC58
.section .patch.item_base_held, "ax", %progbits
    bl _ZN7z3dmods4mm3d12drawItemBaseEPvS1_ii
.section .expect.item_base_held, "", %progbits
    .word 0xEBEEF266 @ bl 0x17EC58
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
