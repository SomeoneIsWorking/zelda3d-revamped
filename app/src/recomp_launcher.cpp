#include "recomp_launcher.hpp"

#include <rl_achievements.h>

namespace z3d::app {
namespace {

// The app's name in the launcher's catalogue (recomplauncher.json's repo).
constexpr const char *kGame = "zelda3d-revamped";

} // namespace

RecompLauncher::RecompLauncher(const std::string &version) {
  rl_ach_set_info(kGame, version.c_str());
  // No console memory: the app reads the game's and sends events.
  (void)rl_ach_init("", nullptr, nullptr);
}

RecompLauncher::~RecompLauncher() {
  rl_ach_shutdown();
}

void RecompLauncher::frame() {
  rl_ach_frame();
}

void RecompLauncher::saveLoaded() {
  rl_ach_save_loaded();
}

void RecompLauncher::earned(const std::string &id) {
  rl_ach_event(id.c_str());
}

void RecompLauncher::hadEarlier(const std::string &id) {
  rl_ach_event_earlier(id.c_str());
}

void RecompLauncher::casual() {
  rl_ach_casual("debug");
}

bool RecompLauncher::tellsPlayer() {
  return rl_ach_quiet_toasts() != 0;
}

} // namespace z3d::app
