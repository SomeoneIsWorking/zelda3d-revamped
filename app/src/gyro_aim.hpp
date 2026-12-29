// The gyroscopes the player holds: each open pad's own, and on a phone or tablet the device's. One
// at a time turns the aim (mouse_aim.hpp takes it): that of the pad last pressed, else the
// device's. They are on only while a game plays with its "Gyro aiming" on.
#pragma once

#include "gyro_turn.hpp"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_sensor.h>
#include <SDL3/SDL_video.h>

#include <array>
#include <optional>
#include <vector>

union SDL_Event;

namespace z3d::app {

// A device's sample on the axes of its screen as it is turned now: `natural` is how the sensor's
// axes lie, x right and y up.
[[nodiscard]] SensorAxes onScreen(const SensorAxes &sample, SDL_DisplayOrientation current,
                                  SDL_DisplayOrientation natural);

class GyroAim {
public:
  // A game's options for it.
  struct Choice {
    bool on = true;
    // View degrees per degree the device turned.
    double scale = 1.0;
    // Up and down turned around.
    bool inverted = false;
  };

  // Without `ownDevice` the pads' alone are read.
  explicit GyroAim(bool ownDevice) : ownDevice_(ownDevice) {
  }
  ~GyroAim();
  GyroAim(const GyroAim &) = delete;
  GyroAim &operator=(const GyroAim &) = delete;
  GyroAim(GyroAim &&) = delete;
  GyroAim &operator=(GyroAim &&) = delete;

  // A pad came, went, or had a button pressed.
  void opened(SDL_Gamepad *pad);
  void closed(SDL_JoystickID pad);
  void pressed(SDL_JoystickID pad) {
    lastPad_ = pad;
  }
  void handle(const SDL_Event &event);
  void choose(const Choice &choice);
  // Whether a game plays.
  void listen(bool listening);
  // The view's turn in degrees, right and down, since the last call. `byTouch`: the player's hands
  // are on the screen, not on a pad.
  [[nodiscard]] std::array<double, 2> takeTurn(bool byTouch);

private:
  struct Gyro {
    GyroTurn turn;
    // The view's turn not taken yet.
    std::array<double, 2> turned{};

    void sample(SDL_SensorType sensor, const SensorAxes &data, uint64_t nanoseconds);
  };
  struct Pad {
    SDL_JoystickID id = 0;
    Gyro gyro;
  };

  // Switches every sensor to what `choice_` and `listening_` ask.
  void apply();
  void openDevice();
  void closeDevice();
  [[nodiscard]] Gyro *inUse(bool byTouch);

  bool ownDevice_;
  Choice choice_;
  bool listening_ = false;
  // The app is away from the screen.
  bool away_ = false;
  // The pads that have a gyroscope.
  std::vector<Pad> pads_;
  std::optional<SDL_JoystickID> lastPad_;
  Gyro device_;
  // The device's open gyroscope and accelerometer.
  std::vector<SDL_Sensor *> sensors_;
};

} // namespace z3d::app
