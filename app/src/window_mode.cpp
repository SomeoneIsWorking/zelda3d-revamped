#include "window_mode.hpp"

#include <utility>

namespace z3d::app {

WindowMode::WindowMode(std::filesystem::path stored, bool startFullscreen)
    : kept_(std::move(stored), {.name = "fullscreen"}), fullscreen_(startFullscreen || kept_.on()) {
}

void WindowMode::setFullscreen(bool fullscreen) {
  fullscreen_ = fullscreen;
  kept_.set(fullscreen);
}

} // namespace z3d::app
