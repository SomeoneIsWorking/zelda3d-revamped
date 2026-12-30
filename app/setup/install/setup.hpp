// A game's set made from the player's own files: the one call that sets a game up.
#pragma once

#include "base/kit.hpp"
#include "formats/source_check.hpp"
#include "imaging/app_keys.hpp"
#include "install/game_set.hpp"
#include "install/player_files.hpp"

#include <filesystem>
#include <string>

namespace z3d::setup {

// A set's options manifest in the user folder, which is there when the set is.
[[nodiscard]] std::filesystem::path manifestOf(const std::string &titleId);

// A game's textures folder in the user folder, where the core reads them.
[[nodiscard]] std::filesystem::path texturesOf(const std::filesystem::path &user,
                                               const std::string &titleId);

// Makes `game`'s set from the player's dump and mods and puts it in `user`, the app's user folder,
// in place of the last one; a texture pack copied into the game's textures folder becomes its own
// (copied_pack.hpp). `keys` are the app's bindings, which the keyboard's prompts show. `say`
// takes a line a stage. Refused, with the last set as it was, when something the player has is not
// what the set is made from.
void setUp(const Kit &kit, const GameName &game, const PlayerFiles &player,
           const std::filesystem::path &user, const AppKeys &keys, const Say &say);

} // namespace z3d::setup
