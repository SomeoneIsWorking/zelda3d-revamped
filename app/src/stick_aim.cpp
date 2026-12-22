#include "stick_aim.hpp"

#include <algorithm>
#include <cmath>

namespace z3d::app {
namespace {

// A pad's stick rests within this of its centre; the response starts at its edge.
constexpr double kDeadZone = 0.12;
// The turn of a full push, in view degrees a second. The games' own is about 72.
constexpr double kFullRate = 120.0;

} // namespace

std::array<double, 2> stickTurnRate(const std::array<float, 2> &stick) {
  const double push = std::hypot(static_cast<double>(stick[0]), static_cast<double>(stick[1]));
  if (push <= kDeadZone) {
    return {};
  }
  const double past = (std::min(push, 1.0) - kDeadZone) / (1.0 - kDeadZone);
  const double rate = kFullRate * past * past / push;
  return {stick[0] * rate, stick[1] * rate};
}

} // namespace z3d::app
