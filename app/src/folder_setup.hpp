// The folder questions: the folder of the player's dumps on the first run, and from the picker's
// options that and then the folder of their mod downloads, each asked on the shared setup screen
// (setup-ui) in the game window, chosen in the folder browser and kept with the player's files
// (setup::PlayerFiles). Asked again, a
// question the player dismisses keeps its folder.
#pragma once

#include "app_config.hpp"

#include "install/player_files.hpp"

namespace z3d::app {

class GameWindow;
class PadInput;

class FolderSetup {
public:
  FolderSetup(GameWindow &window, const PadInput &pad, const AppConfig &config,
              setup::PlayerFiles &player)
      : window_(window), pad_(pad), config_(config), player_(player) {
  }

  enum class Asking { First, Again };
  // False when the window closes before both questions are answered.
  [[nodiscard]] bool run(Asking asking);

private:
  GameWindow &window_;
  const PadInput &pad_;
  const AppConfig &config_;
  setup::PlayerFiles &player_;
};

} // namespace z3d::app
