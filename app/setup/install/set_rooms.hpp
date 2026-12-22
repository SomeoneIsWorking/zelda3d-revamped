// Every room a set changes: its floors mapped by position, its ground faded over the floors it
// meets, its grass cards and hanging moss given way to the lawn and the ivy the app draws, those
// files, and the rooms with their stairs stepped.
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"
#include "formats/texture_pack.hpp"
#include "install/game_files.hpp"
#include "install/game_set.hpp"

#include <map>
#include <string>

namespace z3d::setup {

struct SetRooms {
  // The changed files by romfs path, the lawn's and the ivy's among them.
  Files files;
  // The texture pack's images that hide the painted vines under the ivy, by file name.
  Files hiddenVines;
  // Each choice of stairs' files by romfs path, by its folder; what the player's choice has lies
  // over `files`.
  std::map<std::string, Files> stairs;
  // The stone steps' images for the texture pack, by file name.
  Files stone;
};

// `code` is the game's with the base mod's patch, which holds its scene table; `pack` may be null.
[[nodiscard]] SetRooms setRooms(const Kit &kit, const GameSet &set, const GameFiles &files,
                                const TexturePack *pack, const Bytes &code);

} // namespace z3d::setup
