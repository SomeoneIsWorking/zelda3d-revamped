// The games the app can boot: the player's dumps that we have a set for, each with its title and
// icon read from the dump.
#pragma once

#include "app_config.hpp"

#include "install/player_files.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace z3d::app {

struct Game {
  // What booting it needs.
  GameSetup setup;
  // From the dump's SMDH: the English short title, and the large icon as RGBA8888 rows.
  std::string title;
  std::vector<uint32_t> icon;
  int iconSize = 0;
};

class GameLibrary {
public:
  // It is empty until the player has said where their dumps are (folder_setup.hpp).
  static GameLibrary load(const setup::Kit &kit, const setup::PlayerFiles &player);

  [[nodiscard]] const std::vector<Game> &games() const {
    return games_;
  }

private:
  std::vector<Game> games_;
};

} // namespace z3d::app
