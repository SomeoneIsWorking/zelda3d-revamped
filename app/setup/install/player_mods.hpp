// The texture pack a set is made with, among the player's downloads.
#pragma once

#include "formats/source_check.hpp"
#include "install/game_set.hpp"
#include "install/player_files.hpp"

#include <filesystem>
#include <optional>

namespace z3d::setup {

// Unpacks into `user` what the player's folders hold of any of the games' packs, still in its
// archive.
void unpackPacks(const PlayerFiles &player, const Say &say, const std::filesystem::path &user);
// The texture pack of `set` in them, once they are unpacked; none when the player has none.
[[nodiscard]] std::optional<std::filesystem::path> playerPack(const GameSet &set,
                                                              const PlayerFiles &player,
                                                              const Say &say,
                                                              const std::filesystem::path &user);

} // namespace z3d::setup
