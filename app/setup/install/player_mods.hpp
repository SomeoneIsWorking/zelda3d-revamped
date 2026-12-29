// The mods a set is made from, among the player's downloads or fetched.
#pragma once

#include "formats/source_check.hpp"
#include "install/game_set.hpp"
#include "install/player_files.hpp"

#include <filesystem>
#include <optional>

namespace z3d::setup {

struct PlayerMods {
  // The base mod's folder; none for a set without one.
  std::optional<std::filesystem::path> base;
  // The texture pack's; none when the player has none.
  std::optional<std::filesystem::path> textures;
};

// Unpacks into `user` what the player's folders hold of any of our games' mods, still in its
// archive, and finds the set's. A base mod the player has no copy of is downloaded into `user`.
// Refused when it cannot be had.
[[nodiscard]] PlayerMods playerMods(const GameSet &set, const PlayerFiles &player, const Say &say,
                                    const std::filesystem::path &user);
// The texture pack of `set` in them, once they are unpacked.
[[nodiscard]] std::optional<std::filesystem::path> playerPack(const GameSet &set,
                                                              const PlayerFiles &player,
                                                              const Say &say,
                                                              const std::filesystem::path &user);

} // namespace z3d::setup
