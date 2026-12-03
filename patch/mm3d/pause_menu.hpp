// The pause menus' single-screen design (docs/plans/single-screen-menu-mockups.md): the option
// that picks it and the header of tabs every screen shares, made from the game's own layouts.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// The header's tabs, in its order.
enum class MenuTab : uint8_t { Items, Masks, Songs, Map, Notebook };
inline constexpr size_t kMenuTabCount = 5;

// The player's choice (options.toml menu_layout): the single-screen design over the game's screens.
bool singleScreenMenus();

// With the single-screen menus, the tabs queued along the screen's title bar in place of its
// title, `selected` lit; else the title bar's own title.
void drawMenuHeader(void *manager, MenuTab selected, void *titleBar);

} // namespace z3dmods::mm3d
