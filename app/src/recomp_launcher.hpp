// RecompLauncher's achievements: started by it, the app tells it of each one through its library
// (github.com/elripalda/RecompAchievements), and the launcher tells the player and keeps them. The
// events are the achievements' ids; the launcher's list is written from ours (z3dmods
// achievements). Started any other way, every call does nothing.
#pragma once

#include <string>

namespace z3d::app {

// The library has one session for the program: made once, at the start.
class RecompLauncher {
public:
  explicit RecompLauncher(const std::string &version);
  ~RecompLauncher();
  RecompLauncher(const RecompLauncher &) = delete;
  RecompLauncher &operator=(const RecompLauncher &) = delete;
  RecompLauncher(RecompLauncher &&) = delete;
  RecompLauncher &operator=(RecompLauncher &&) = delete;

  // Once a frame while a game runs: what the launcher sent is read, what waited is sent.
  static void frame();
  static void saveLoaded();
  static void earned(const std::string &id);
  // One a loaded file already had.
  static void hadEarlier(const std::string &id);
  // Nothing earned from now on counts as the player's doing alone.
  static void casual();
  // Whether the launcher shows its own notice of one earned.
  [[nodiscard]] static bool tellsPlayer();
};

} // namespace z3d::app
