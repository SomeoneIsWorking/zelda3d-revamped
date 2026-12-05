// The pause menus' single-screen design (docs/plans/single-screen-menu-mockups.md): the option
// that picks it and the frame every tab shares, drawn with our own art (menu_canvas.hpp).
#pragma once

#include "menu_canvas.hpp"
#include "menu_text.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// The header's tabs, in its order.
enum class MenuTab : uint8_t { Items, Masks, Songs, Map, Notebook };
inline constexpr size_t kMenuTabCount = 5;

// The player's choice (options.toml menu_layout): the single-screen design over the game's screens.
bool singleScreenMenus();

// The single-screen menus' tabs on L and R and on a click, and a click on a footer prompt pressing
// its button, before the screen's update reads them (hooks.s).
void updateMenuTabs();

// The stylus while a tab is up (top_touch_screen.cpp readTouch): whether a tab took it (the Map
// tab leaves the game its map below the header).
bool readMenuTouch(void *status);

// Whether the save holds the Bombers' Notebook, which the Notebook tab opens (notebook.cpp).
bool notebookOwned();

// The header alone (the tabs with `selected` lit, the day and the clock) over a screen the game
// draws whole, in the orders after `after`.
void drawMenuHeader(void *manager, MenuTab selected, uint32_t after);

// A footer prompt: its button's pill, the pill's left, the words after it and the button a click
// on it presses (0: none, as for a slot's).
struct MenuPrompt {
  const AtlasPiece *pill;
  float left;
  int32_t message;
  uint32_t button;
};
inline constexpr size_t kMenuPromptsMost = 3;
inline constexpr float kMenuCloseLeft = 338.0F;
inline constexpr MenuPrompt kMenuClose{&kAtlasPillB, kMenuCloseLeft, kMenuTextClose, kButtonB};

// Starts the frame's menu on the top screen: the panel, the tabs with `selected` lit, the day and
// the clock, and the footer: the slots' keys hint where `slotsHint`, and `count` prompts. The
// tab's own parts go on the canvas returned, over the frame.
MenuCanvas &beginMenu(void *manager, MenuTab selected, bool slotsHint, const MenuPrompt *prompts,
                      size_t count);

// A time of day, minutes from midnight, as "6:10" in the clock's digits at `scale`: its width, and
// drawn from x with its middle on `middle`, the x it ends at.
float menuTimeWidth(uint32_t minutes, float scale);
float drawMenuTime(MenuCanvas &canvas, uint32_t minutes, float x, float middle, float scale);

// "20 / 30" (or "20" without a capacity) in the clock's digits at `scale`, from x with its middle
// on `middle`; the x it ends at.
float drawMenuCount(MenuCanvas &canvas, uint32_t count, uint32_t capacity, float x, float middle,
                    float scale);

// The eleven slots with their items, the label above them, their top left at (x, y); the slots
// holding `item`, or the song list entry `song` less one, ringed.
void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, uint8_t song);

// The slots this frame's click is on, a bit a slot, as the slots last drawn place them; the click
// is taken (slot_items.cpp assigns as a slot's button does).
uint32_t clickedMenuSlots();

} // namespace z3dmods::mm3d
