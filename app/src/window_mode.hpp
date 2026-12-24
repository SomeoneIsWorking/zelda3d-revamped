// Whether the player's window is fullscreen, kept in <user>/window.json for every game and the
// picker. Nothing chosen means fullscreen.
#pragma once

#include "stored_switch.hpp"

#include <filesystem>

namespace z3d::app {

class WindowMode {
public:
  // An empty path keeps the default and saves nothing (hidden runs). `startFullscreen` opens this
  // run full screen whatever the player keeps, and saves nothing by itself.
  WindowMode(std::filesystem::path stored, bool startFullscreen);

  [[nodiscard]] bool fullscreen() const {
    return fullscreen_;
  }
  void setFullscreen(bool fullscreen);

private:
  StoredSwitch kept_;
  bool fullscreen_;
};

} // namespace z3d::app
