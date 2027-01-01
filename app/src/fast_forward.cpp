#include "fast_forward.hpp"

#include "core_settings.hpp"
#include "emulator.hpp"
#include "game_options.hpp"

#include <lucent/log.h>

namespace z3d::app {

FastForward::~FastForward() {
  setRunning(false);
}

void FastForward::toggle() {
  if (speed() <= 1.0) {
    return;
  }
  wanted_ = !wanted_;
  lucent::info("z3d", "fast-forward {}", wanted_ ? "on" : "off");
  apply();
}

void FastForward::setRunning(bool running) {
  running_ = running;
  apply();
}

double FastForward::speed() const {
  return options_.fastForward();
}

void FastForward::apply() {
  const double wanted = running_ && on() ? speed() : 1.0;
  if (wanted == applied_) {
    return;
  }
  applied_ = wanted;
  setPlaySpeed(wanted);
  emulator_.stretchSound(wanted > 1.0);
  emulator_.restartFlips();
  lucent::info("z3d", "the game runs at {}x", wanted);
}

} // namespace z3d::app
