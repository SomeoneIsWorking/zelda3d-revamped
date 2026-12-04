// The pause menus' single-screen design (docs/plans/single-screen-menu-mockups.md): the option
// that picks it and the frame every tab shares, drawn with our own art (menu_canvas.hpp).
#pragma once

#include "menu_canvas.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// The header's tabs, in its order.
enum class MenuTab : uint8_t { Items, Masks, Songs, Map, Notebook };
inline constexpr size_t kMenuTabCount = 5;

// The player's choice (options.toml menu_layout): the single-screen design over the game's screens.
bool singleScreenMenus();

// The single-screen menus' tabs on L and R, before the screen's update reads them (hooks.s).
void updateMenuTabs();

// Whether the save holds the Bombers' Notebook, which the Notebook tab opens (notebook.cpp).
bool notebookOwned();

// The header alone (the tabs with `selected` lit, the day and the clock) over a screen the game
// draws whole, in the orders after `after`.
void drawMenuHeader(void *manager, MenuTab selected, uint32_t after);

// Starts the frame's menu on the top screen: the panel, the tabs with `selected` lit, the day and
// the clock, and the footer's prompts (Play only where songs are played). The tab's own parts go
// on the canvas returned, over the frame.
MenuCanvas &beginMenu(void *manager, MenuTab selected, bool play);

// The eleven slots with their items, the label above them, their top left at (x, y); the slots
// holding `item`, or the song list entry `song` less one, ringed.
void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, uint8_t song);

} // namespace z3dmods::mm3d
