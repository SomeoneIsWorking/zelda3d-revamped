#include "display_loss.hpp"

namespace z3d::app {

// Windows' desktop outlives its programs.
DisplayLoss::~DisplayLoss() = default;

void DisplayLoss::watch(void * /*waylandDisplay*/) {
}

} // namespace z3d::app
