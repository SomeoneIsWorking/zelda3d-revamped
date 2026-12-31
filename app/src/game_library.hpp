// The games the app can boot: the player's dumps that we have a set for, each with its title
// read from the dump.
#pragma once

#include "app_config.hpp"

#include "install/player_files.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::app {

struct Game {
  // What booting it needs.
  GameSetup setup;
  // The dump's English short title.
  std::string title;
};

class GameLibrary {
public:
  // What booting `game` from `dump` needs.
  [[nodiscard]] static GameSetup setupOf(const setup::Kit &kit, const setup::GameName &game,
                                         const std::filesystem::path &dump);
  // It is empty until the player has said where their dumps are (folder_setup.hpp).
  static GameLibrary load(const setup::Kit &kit, const setup::PlayerFiles &player);

  [[nodiscard]] const std::vector<Game> &games() const {
    return games_;
  }
  // Whether the dump found for the game of this name could not be read, which leaves it out.
  [[nodiscard]] bool damaged(std::string_view name) const {
    return std::ranges::find(damaged_, name) != damaged_.end();
  }

private:
  std::vector<Game> games_;
  std::vector<std::string> damaged_;
};

} // namespace z3d::app
