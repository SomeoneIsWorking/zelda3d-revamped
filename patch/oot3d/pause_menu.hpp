// The pause menus' single-screen design (docs/plans/oot3d-single-screen.md, after MM3D's): the
// option that picks it, the tabs over the game's three screens and the frame every tab shares,
// drawn with our canvas (menu_canvas.hpp). The tabs' own parts are menu_tabs.cpp's.
#pragma once

#include "menu_canvas.hpp"
#include "menu_text.hpp"
#include "stylus.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::oot3d {

// The header's tabs, in its order. The item screen shows Items, the gear screen Gear, Quest and
// Songs, the map screen Map.
enum class MenuTab : uint8_t { Items, Gear, Quest, Songs, Map };
inline constexpr size_t kMenuTabCount = 5;

// The player's choice (options.toml menu_layout): the single-screen design over the game's screens.
bool singleScreenMenus();
// Whether that design is the N64 game's room of pages (room_menu.hpp) rather than the tabs.
bool roomMenus();

// The single-screen menus over the scene: while the item, gear or map screen is up (its state word
// not MENU_SCREEN_CLOSED) they are drawn over the game's own top screen, not swapped onto it
// (one_screen.cpp), and come in and go as the game's screens open and close.
bool menusComposited();
// Whether the room is up: nothing of the top screen's own menu parts shows with it.
bool roomUp();
// How much of the menus shows, 0 to 1: up over the game's opening (state word 13, its top screen
// dimming), down over its closing (14). 1 in the game-screens design.
float menuPresence();

// With the pause screens (pause_screens.cpp initItemMenu): the canvas's layouts are to be made
// again.
void buildPauseMenu();

// ItemMenu_Update, GearMenu_Update and MapMenu_Update, overridden (hooks.s): in the single-screen
// design L and R step through the header's tabs, and the gear screen's tabs take the pad; then the
// game's update.
void updateItemMenu(void *menus);
void updateGearMenu();
void updateMapMenu(void *menus);

// GearMenu_Draw and MapMenu_Draw, overridden (hooks.s): the game's, or in the single-screen design
// the gear screen's tab ours and the map under our header.
void drawGearMenu();
void drawMapMenu();
// Whether the Map tab shows the overworld's map, not a dungeon's.
bool overworldMapShown();
// The single-screen Map tab's scale of the game's map while the tab is up: the touch screen's
// projection is scaled by it (one_screen.cpp), and the menus' frame and the stylus's hit
// tests undo it.
bool mapTabScale(ScreenScale &placing);
// Where a touch on the map falls on the game's own map screen, which is drawn smaller on the Map
// tab and on the room's page.
PagePoint onMapScreen(const PagePoint &touch);
// Whether the map screen is up in the single-screen design.
bool mapTabUp();
// SaveMenu_Draw (0x425298), overridden: the game's, and the device's B over BACK's.
void drawSaveMenu();
// From ItemMenu_Draw (pause_screens.cpp): whether the Items tab was drawn in place of the screen.
bool drawItemsTab();

// The song the Songs tab shows, as slot_items.cpp numbers songs (Minuet first), or kSongOcarina
// (menu_state.hpp), while it is up and the song is learned; -1 otherwise.
int32_t menuSongShown();
// The song the Songs tab's A took for a slot's button to assign, the same numbering, or -1; and
// the taken song put back (assigned, or B), with the cancel sound where `sound`.
int32_t menuSongTaken();
void dropMenuSong(bool sound = false);

// A prompt: its button's glyph, the words after it and the button a click on it presses (0 for
// none).
struct MenuPrompt {
  MenuIcon icon;
  int32_t message;
  uint32_t button;
};
inline constexpr size_t kMenuPromptsMost = 4;
inline constexpr MenuPrompt kMenuSelect{kIconStick, kMenuTextSelect, 0};
inline constexpr MenuPrompt kMenuClose{kIconB, kMenuTextClose, kButtonB};

// Starts the frame's menu at `alpha`: the panel, the tabs with `selected` lit and the buttons that
// step between them, and the footer: message `hint` at the left (0 for none) and `count` prompts
// from the right. The tab's own parts go on the canvas returned, over the frame; the frame ends
// with endMenu.
MenuCanvas &beginMenu(float alpha, MenuTab selected, int32_t hint, const MenuPrompt *prompts,
                      size_t count);
void endMenu();

// The game's own pause screens (Game screens): the screen up, and its prompts drawn over it from
// its draw (pause_screens.cpp): on each tab the button that steps to it, the device's B on BACK,
// and what A and the stick do between BACK and the tabs.
enum class PauseScreen : uint8_t { Items, Gear, Map };
void drawScreenPrompts(PauseScreen screen);

// "20" or "20 / 30" in the atlas's digits at `scale`, from x with its middle on `middle`; the x it
// ends at.
float drawMenuCount(MenuCanvas &canvas, uint32_t count, uint32_t capacity, float x, float middle,
                    float scale);

// The eleven slots with their items, the label above them, their top left at (x, y); the slots
// holding `item`, or song `song` (menuSongShown's numbering), ringed.
void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, int32_t song);

// The mouse (the app's stylus, over the top screen's middle 320 columns): whether the game's own
// hit tests are kept from this touch (pause_screens.cpp touchInRect). The tabs take every touch
// but the Map tab's below its header.
bool menuTakesTouch();
// The slots clicked on the menus since the last call (a bit a slot), which assign as the slot's
// key does (slot_items.cpp).
uint32_t takeMenuSlotClicks();
// The slots the menus asked to be pressed once play is back (a song played from the Songs tab).
uint32_t takeMenuSlotPresses();
void pressSlotInPlay(uint32_t slot);

// The tabs (menu_tabs.cpp): each frame's pad on the gear screen's tab `tab`, and each one's draw;
// the buttons the game's own update is then given.
uint32_t updateGearTab(MenuTab tab, uint32_t pressed, uint32_t repeated);
// A click at (x, y), top-screen pixels, on tab `tab`'s own parts: the buttons it presses.
uint32_t clickTab(MenuTab tab, float x, float y);
void drawItemsTabParts();
void drawGearTabParts(MenuCanvas &canvas, MenuTab tab);
// The prompts the gear screen's tab adds (A's and X's), up to two, into `prompts`: how many.
size_t gearTabPrompts(MenuTab tab, MenuPrompt *prompts);
// Whether A on the gear screen's cell `cell` (GEAR_MENU_CELL_*) equips it.
bool gearCellEquips(int32_t cell);
// What A does on the item screen's grid now: Place while an item is being moved, on an item Take
// in the single-screen menus (a slot's button then assigns it) and Move on the game's screens,
// else nothing (0); a menu text.
int32_t itemMenuAction();
// X changes the arrows of the Bow under the item screen's cursor: its menu text, or 0.
int32_t itemArrows();
int32_t songsTabShown();

} // namespace z3dmods::oot3d
