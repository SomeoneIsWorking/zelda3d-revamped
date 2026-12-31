// The screens' own layouts, each queued through the drawer below in place of the game's queueing
// (layout_draws.cpp). Each takes LayoutDrawManager_Draw's arguments: the manager, the layout, the
// queue the game chose and its order there.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's LayoutDrawManager_Draw, from hooks.s.
void drawLayoutGame(void *manager, void *layout, int32_t queue, int32_t order);

// MessageMgr_DrawWindow's window (item_screens.cpp).
void drawMessageWindow(void *manager, void *window, int32_t queue, int32_t order);

// The Items and Masks screens (item_screens.cpp): ItemScreen_DrawCursor's cursors,
// ItemScreen_DrawBase's unk_68, unk_70, held and item buttons' icons, each screen's page and its
// cells.
void drawItemCursor(void *manager, void *layout, int32_t queue, int32_t order);
void drawItemBase(void *manager, void *layout, int32_t queue, int32_t order);
void skipItemButtonIcon(void *manager, void *layout, int32_t queue, int32_t order);
void drawItemCell(void *manager, void *layout, int32_t queue, int32_t order);
void drawItemBackdrop(void *manager, void *layout, int32_t queue, int32_t order);
void drawItemsPage(void *manager, void *layout, int32_t queue, int32_t order);
void drawMasksPage(void *manager, void *layout, int32_t queue, int32_t order);

// The Gear and Map screens' title bar, the Gear screen's page and cursor (gear_screen.cpp).
void drawTitleBar(void *manager, void *layout, int32_t queue, int32_t order);
void drawGearPage(void *manager, void *layout, int32_t queue, int32_t order);
void drawGearCursor(void *manager, void *layout, int32_t queue, int32_t order);

// Not drawn: a touch backdrop, or what a menu of ours draws in its place.
void skipLayout(void *manager, void *layout, int32_t queue, int32_t order);

// The Map screen's page and the top screen's info (map_screen.cpp).
void drawMapPage(void *manager, void *layout, int32_t queue, int32_t order);
void drawMapInfo(void *manager, void *layout, int32_t queue, int32_t order);

// The Ocarina screen's play page, song list and its cursor (ocarina_screen.cpp).
void drawOcarinaPlay(void *manager, void *layout, int32_t queue, int32_t order);
void drawOcarinaList(void *manager, void *layout, int32_t queue, int32_t order);
void drawOcarinaCursor(void *manager, void *layout, int32_t queue, int32_t order);

// The title's PRESS START, file select's list and prompts (top_touch_screen.cpp) and its details
// (file_start_page.cpp).
void drawTitlePressStart(void *manager, void *layout, int32_t queue, int32_t order);
void drawFileList(void *manager, void *layout, int32_t queue, int32_t order);
void drawFileDialogs(void *manager, void *layout, int32_t queue, int32_t order);
void drawFileDetails(void *manager, void *layout, int32_t queue, int32_t order);

} // namespace z3dmods::mm3d
