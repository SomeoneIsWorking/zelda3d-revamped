// Dumps put in the app's own folder on the shared storage from a computer, with nothing to tap
// (android-port docs/remote-setup.md: `handed/` there, and what the app answers).
#pragma once

#include "install/player_files.hpp"

#include <filesystem>
#include <string>

namespace z3d::app {

// Takes what was handed over into `<user>/dumps`, which becomes the folder of the player's dumps;
// for an app that has none yet. `user` lies on the shared storage, so a dump is moved, never held
// twice. Why nothing was taken, for the player and the computer both; empty when it was, or when
// nothing waits.
[[nodiscard]] std::string takeHandedDumps(setup::PlayerFiles &player,
                                          const std::filesystem::path &user);

} // namespace z3d::app
