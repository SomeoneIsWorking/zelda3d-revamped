// Dumps put in the app's own folder on the shared storage from a computer, with nothing to tap
// (android-port docs/remote-setup.md: `handed/` there, and what the app answers). They are taken,
// their games set up, and only then is the computer told, which closes the app on that word; a
// start that was cut short is gone on with at the next.
#pragma once

#include "install/player_files.hpp"

#include <android_port/handed_files.h>

#include <filesystem>
#include <string>

namespace z3d::app {

class HandedDumps {
public:
  // `user` lies on the shared storage, so a dump is moved, never held twice.
  HandedDumps(setup::PlayerFiles &player, const std::filesystem::path &user);

  // Takes the dumps of games the player has none of into `<user>/dumps`, which becomes the folder
  // of their dumps; a folder of their own choice is left alone, and the files with it. Why nothing
  // was taken, for the player and the computer both; empty when it was, or when nothing waits.
  [[nodiscard]] std::string take();
  // Whether the computer waits for the games to be set up.
  [[nodiscard]] bool waiting() const {
    return taken_;
  }
  // The games are set up, or, with a `failure`, one is not: the next start tries again.
  void answer(const std::string &failure);

private:
  setup::PlayerFiles &player_;
  std::filesystem::path dumps_;
  android_port::HandedFiles handed_;
  bool taken_ = false;
};

} // namespace z3d::app
