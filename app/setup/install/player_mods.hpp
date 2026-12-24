// The mods a set is made from, among the player's downloads or fetched.
#pragma once

#include "formats/source_check.hpp"
#include "install/game_set.hpp"

#include <filesystem>
#include <optional>

namespace z3d::setup {

struct PlayerMods {
  // The base mod's folder.
  std::filesystem::path base;
  // The texture pack's; none when the player has none.
  std::optional<std::filesystem::path> textures;
};

// Unpacks what lies in `mods`, the player's folder of downloads (it may be empty or not exist), and
// finds the set's in it. A base mod the player has no copy of is downloaded into `user`. Refused
// when one is another version or cannot be had.
[[nodiscard]] PlayerMods playerMods(const GameSet &set, const std::filesystem::path &mods,
                                    const Say &say, const std::filesystem::path &user);

} // namespace z3d::setup
