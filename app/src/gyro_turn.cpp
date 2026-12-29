#include "gyro_turn.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace z3d::app {
namespace {

constexpr double kDegrees = 180.0 / std::numbers::pi;
constexpr double kNanoseconds = 1e9;
// Samples further apart than this, in seconds, have a gap between them.
constexpr double kGap = 0.1;
// A turn slower than the first, in degrees a second, is a still hand's or the sensor's noise; one
// faster than the second counts whole, and between them more and more of it does.
constexpr double kStill = 0.5;
constexpr double kTurning = 1.5;
// Lying still: for this long, in seconds, no axis reads more than this far apart, or further from
// 0 than a sensor's bias, in degrees a second.
constexpr double kRestTime = 1.0;
constexpr double kRestSpread = 0.6;
constexpr double kMostBias = 4.0;
// The accelerometer also reads the hand's push, so the way up follows it over this many seconds;
// the gyroscope carries it in between.
constexpr double kLeanTime = 0.5;
// A turn this much further off the way up still counts whole.
constexpr double kRelax = 1.41;

double secondsSince(const std::optional<uint64_t> &before, uint64_t now) {
  if (!before || now <= *before) {
    return 0.0;
  }
  const double seconds = static_cast<double>(now - *before) / kNanoseconds;
  return seconds > kGap ? 0.0 : seconds;
}

double length(const std::array<double, 3> &vector) {
  return std::hypot(vector[0], vector[1], vector[2]);
}

} // namespace

void GyroTurn::lean(const SensorAxes &acceleration, uint64_t nanoseconds) {
  const Vector pull{acceleration[0], acceleration[1], acceleration[2]};
  const double size = length(pull);
  if (size == 0.0) {
    return;
  }
  const double share = leantAt_ ? secondsSince(leantAt_, nanoseconds) / kLeanTime : 1.0;
  leantAt_ = nanoseconds;
  Vector up{};
  for (size_t axis = 0; axis < up.size(); ++axis) {
    up[axis] = std::lerp(up_[axis], pull[axis] / size, share);
  }
  if (const double whole = length(up); whole > 0.0) {
    up_ = {up[0] / whole, up[1] / whole, up[2] / whole};
  }
}

void GyroTurn::learnRest(const Vector &rate, double seconds) {
  const auto still = [&](size_t axis) {
    return std::abs(rate[axis]) <= kMostBias &&
           std::max(highest_[axis], rate[axis]) - std::min(lowest_[axis], rate[axis]) <=
               kRestSpread;
  };
  if (samples_ == 0 || !still(0) || !still(1) || !still(2)) {
    lowest_ = rate;
    highest_ = rate;
    sum_ = rate;
    samples_ = 1;
    seconds_ = 0.0;
    return;
  }
  for (size_t axis = 0; axis < rate.size(); ++axis) {
    lowest_[axis] = std::min(lowest_[axis], rate[axis]);
    highest_[axis] = std::max(highest_[axis], rate[axis]);
    sum_[axis] += rate[axis];
  }
  ++samples_;
  seconds_ += seconds;
  if (seconds_ >= kRestTime) {
    rest_ = {sum_[0] / samples_, sum_[1] / samples_, sum_[2] / samples_};
    samples_ = 0;
  }
}

std::array<double, 2> GyroTurn::turn(const SensorAxes &rate, uint64_t nanoseconds) {
  const double seconds = secondsSince(turnedAt_, nanoseconds);
  turnedAt_ = nanoseconds;
  Vector turning{rate[0] * kDegrees, rate[1] * kDegrees, rate[2] * kDegrees};
  learnRest(turning, seconds);
  for (size_t axis = 0; axis < turning.size(); ++axis) {
    turning[axis] -= rest_[axis];
  }
  const auto [x, y, z] = turning;
  if (leantAt_) {
    // What stands still in the world turns the other way on the device's axes.
    const double angle = seconds / kDegrees;
    up_ = {up_[0] - (y * up_[2] - z * up_[1]) * angle, up_[1] - (z * up_[0] - x * up_[2]) * angle,
           up_[2] - (x * up_[1] - y * up_[0]) * angle};
  }
  const double counted =
      std::clamp((length(turning) - kStill) / (kTurning - kStill), 0.0, 1.0) * seconds;
  // Sideways lean aside, for it says nothing about which way the device faces.
  const double about = y * up_[1] + z * up_[2];
  const double left = std::copysign(std::min(std::abs(about) * kRelax, std::hypot(y, z)), about);
  return {-left * counted, -x * counted};
}

} // namespace z3d::app
