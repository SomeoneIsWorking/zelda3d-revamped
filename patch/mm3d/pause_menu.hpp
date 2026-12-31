// The pause menus' single-screen design (docs/plans/single-screen-menu-mockups.md): the option
// that picks it and the frame every tab shares, drawn with our own art (menu_canvas.hpp).
#pragma once

#include "menu_canvas.hpp"
#include "menu_text.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// What the player last used, which the app says.
HostDevice deviceInUse();

// The header's tabs, in its order.
enum class MenuTab : uint8_t { Items, Masks, Gear, Songs, Map, Notebook };
inline constexpr size_t kMenuTabCount = 6;

// The player's choice (options.toml menu_layout): the single-screen design over the game's screens.
bool singleScreenMenus();

// Whether they stand as the N64 game's room of pages (options.toml menu_room, room_menu.hpp), and
// whether that room is up: the notebook, the picture and the lists have their own pages.
bool roomMenus();
bool roomUp();
// The room in the place of the page of the screen that is up, over the game's Map page `mapPage`
// where that is it.
void drawRoomMenu(void *manager, void *mapPage = nullptr);
// The Map screen has added its map to the frame's scene, which is then seen through the map's
// camera: it stays in its page's opening, and dark is behind the room.
void surroundMap();
// The game's layout `layout`, queued beside the canvas, put where the room has the map.
void standOnMapPage(const void *layout);

// The single-screen menus' tabs on L and R and on a click, and a click on a footer prompt pressing
// its button, before the screen's update reads them (hooks.s).
void updateMenuTabs();

// The stylus while a tab is up (top_touch_screen.cpp readTouch): whether a tab took it (the Map
// tab leaves the game its map below the header).
bool readMenuTouch(void *status);

// Whether the save holds the Bombers' Notebook, which the Notebook tab opens (notebook.cpp).
bool notebookOwned();

// A footer prompt: its button as a message of one icon, which follows the device in use, the words
// after it and the button a click on it presses.
struct MenuPrompt {
  int32_t icon;
  int32_t message;
  uint32_t button;
};
inline constexpr size_t kMenuPromptsMost = 3;
inline constexpr MenuPrompt kMenuClose{kMenuTextButtonB, kMenuTextClose, kButtonB};

// The game's Map screen: its touch page `page` over the footer's band, which holds the page's place
// name, and under the header: the tabs, or `title` in their place where it is set. Without prompts
// there is no footer. With `paper` the panel's paper covers Termina's map under the page.
void drawMapFrame(void *manager, void *page, uint32_t after, int32_t title,
                  const MenuPrompt *prompts, size_t count, bool paper);

// Starts the frame's menu on the top screen: the panel, the tabs with `selected` lit, the day and
// the clock, and the footer: the message `hint` at its left (0: none) and `count` prompts from the
// right. The tab's own parts go on the canvas returned, over the frame.
MenuCanvas &beginMenu(void *manager, MenuTab selected, int32_t hint, const MenuPrompt *prompts,
                      size_t count);

// The same for a tab whose entries go on slots. A takes the cursor's entry, where it is `takeable`,
// and while it is taken any slot's button assigns it and A puts it back; the keyboard's slot keys
// assign without it. `more` is the tab's own prompt, or null.
MenuCanvas &beginAssignMenu(void *manager, MenuTab selected, bool taken, bool takeable,
                            const MenuPrompt *more);

// A page without the frame, for the notebook as the N64 game has it, and its prompts, laid last.
MenuCanvas &beginSheet(void *manager);
void drawSheetPrompts(const MenuPrompt *prompts, size_t count);

// The same frame for a choice a talk asks for: a title in the tabs' place, without a hint.
MenuCanvas &beginChoice(void *manager, int32_t title, const MenuPrompt *prompts, size_t count);

// The Gear tab's header and the footer's prompts, over a picture the game shows on the whole top
// screen.
void drawPictureFrame(void *manager, const MenuPrompt *prompts, size_t count);

// One prompt over the game's own picture on a dark ground, from x with its middle on `middle`,
// after the order `after` of the top queue; its right edge.
float drawLonePrompt(void *manager, uint32_t after, const MenuPrompt &prompt, float x,
                     float middle);

// A cell `size` across with its top left at (left, top), the cursor around it where `selected`.
void drawMenuCell(MenuCanvas &canvas, float left, float top, float size, bool filled,
                  bool selected);

// The gold rule down the menu between its two sides.
inline constexpr float kMenuRuleX = 196.0F;
void drawMenuRule(MenuCanvas &canvas, float x = kMenuRuleX);

// A time of day, minutes from midnight, as "6:10" in the clock's digits at `scale`: its width, and
// drawn from x with its middle on `middle`, the x it ends at.
float menuTimeWidth(uint32_t minutes, float scale);
float drawMenuTime(MenuCanvas &canvas, uint32_t minutes, float x, float middle, float scale,
                   bool onStone = false);

// "20 / 30" (or "20" without a capacity) in the clock's digits at `scale`, from x with its middle
// on `middle`; the x it ends at.
float drawMenuCount(MenuCanvas &canvas, uint32_t count, uint32_t capacity, float x, float middle,
                    float scale);

// The device's slots with their items, the label above them, their top left at (x, y); the slots
// holding `item`, or the song list entry `song` less one, ringed.
void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, uint8_t song);

// The slots this frame's click is on, a bit a slot, as the slots last drawn place them; the click
// is taken (slot_items.cpp assigns as a slot's button does).
uint32_t clickedMenuSlots();

} // namespace z3dmods::mm3d
