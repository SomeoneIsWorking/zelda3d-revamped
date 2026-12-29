// How far one gyroscope turned, as the view's turn: the angle it turned by, sample by sample on
// the sensor's own clock, so nothing is lost or counted twice however late the samples are read.
// Up and down come from its pitch; left and right from its turn about the way up, however it is
// held, so turning it and tilting it both work (the "player space" of gyro aiming). Only its bias
// (what it reads lying still) is learnt over time: the turn itself is never smoothed.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace z3d::app {

// On SDL's axes for a pad held in front of the player: x right, y up, z to the player;
// right-handed.
using SensorAxes = std::array<float, 3>;

class GyroTurn {
public:
  // The accelerometer's sample: at rest it points up. Without one the device is taken as held
  // level.
  void lean(const SensorAxes &acceleration, uint64_t nanoseconds);
  // The view's turn in degrees, right and down, for the gyroscope's sample, in radians a second.
  // None for a device that lies still, and none for the time of a gap in the samples.
  [[nodiscard]] std::array<double, 2> turn(const SensorAxes &rate, uint64_t nanoseconds);

private:
  using Vector = std::array<double, 3>;

  // Takes the bias from the last second when the device lay still in it.
  void learnRest(const Vector &rate, double seconds);

  std::optional<uint64_t> turnedAt_;
  std::optional<uint64_t> leantAt_;
  // The way up on the device's axes.
  Vector up_{0.0, 1.0, 0.0};
  // The bias, in degrees a second.
  Vector rest_{};
  // The samples since `rest_` or a movement: their bounds, their sum and their time.
  Vector lowest_{};
  Vector highest_{};
  Vector sum_{};
  uint32_t samples_ = 0;
  double seconds_ = 0.0;
};

} // namespace z3d::app
