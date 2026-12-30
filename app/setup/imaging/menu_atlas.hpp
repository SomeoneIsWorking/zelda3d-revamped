// The single-screen pause menus' own art, one atlas drawn with the patch
// (tools/z3dmods/menu_atlas.py), which holds a small copy of it: the pack's image that replaces
// that copy.
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"

#include <string_view>

namespace z3d::setup {

struct MenuAtlas {
  Files images;
  // The same for the pack's touch variant, whose pieces name no button, and its PlayStation one.
  Files touch;
  Files playStation;
};

// By its file name, as a pack with `newHash` names textures (formats/pica_texture.hpp). Nothing for
// a game whose menus have no atlas.
[[nodiscard]] MenuAtlas menuAtlas(const Kit &kit, std::string_view game, bool newHash);

} // namespace z3d::setup
