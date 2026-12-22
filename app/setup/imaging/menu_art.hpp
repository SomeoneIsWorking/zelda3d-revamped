// Our own menu pieces, drawn at a texture pack's scale into a menu sheet's empty cells (hud.hpp's
// "ui" edits): the inventory's panel, cut by the patch for nine-slicing, and its rounded item cell
// (patch/oot3d/inventory_screen.cpp).
#pragma once

#include "imaging/image.hpp"

#include <string_view>

namespace z3d::setup {

// The piece `name` of `size` pixels, `scale` of them to one of the menu's.
[[nodiscard]] Image menuPiece(std::string_view name, Size size, int scale);

} // namespace z3d::setup
