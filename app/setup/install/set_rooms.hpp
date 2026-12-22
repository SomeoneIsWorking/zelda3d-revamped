// Every room a set changes: its floors mapped by position, its ground faded over the floors it
// meets, its grass cards and hanging moss given way to the lawn and the ivy the app draws, and
// those files.
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"
#include "formats/texture_pack.hpp"
#include "install/game_files.hpp"
#include "install/game_set.hpp"

namespace z3d::setup {

struct SetRooms {
  // The changed files by romfs path, the lawn's and the ivy's among them.
  Files files;
  // The texture pack's images that hide the painted vines under the ivy, by file name.
  Files hiddenVines;
};

// `code` is the game's with the base mod's patch, which holds its scene table; `pack` may be null.
[[nodiscard]] SetRooms setRooms(const Kit &kit, const GameSet &set, const GameFiles &files,
                                const TexturePack *pack, const Bytes &code);

} // namespace z3d::setup
