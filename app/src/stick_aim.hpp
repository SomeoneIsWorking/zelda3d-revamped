// How far a pad's stick turns the aim: the one response both sticks have while the app aims with
// them (mouse_aim.hpp).
#pragma once

#include <array>

namespace z3d::app {

// The view's turn in degrees a second, right and up, for a stick at x right and y up, -1..1. A
// push near the centre turns slowly, so a small one places the aim, and a full one is brisk.
[[nodiscard]] std::array<double, 2> stickTurnRate(const std::array<float, 2> &stick);

} // namespace z3d::app
