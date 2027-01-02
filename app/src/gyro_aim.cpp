#include "gyro_aim.hpp"

#include <lucent/log.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <memory>
#include <span>
#include <utility>

namespace z3d::app {
namespace {

constexpr std::array kSensors{SDL_SENSOR_GYRO, SDL_SENSOR_ACCEL};

// Quarter turns, counter-clockwise, of a device from its portrait; -1 for an unknown one.
int quarters(SDL_DisplayOrientation orientation) {
  switch (orientation) {
  case SDL_ORIENTATION_PORTRAIT:
    return 0;
  case SDL_ORIENTATION_LANDSCAPE:
    return 1;
  case SDL_ORIENTATION_PORTRAIT_FLIPPED:
    return 2;
  case SDL_ORIENTATION_LANDSCAPE_FLIPPED:
    return 3;
  default:
    return -1;
  }
}

} // namespace

SensorAxes onScreen(const SensorAxes &sample, SDL_DisplayOrientation current,
                    SDL_DisplayOrientation natural) {
  const auto [x, y, z] = sample;
  const int now = quarters(current);
  const int made = quarters(natural);
  if (now < 0 || made < 0) {
    return sample;
  }
  switch ((now - made + 4) % 4) {
  case 1:
    return {-y, x, z};
  case 2:
    return {-x, -y, z};
  case 3:
    return {y, -x, z};
  default:
    return sample;
  }
}

GyroAim::~GyroAim() {
  closeDevice();
}

void GyroAim::Gyro::sample(SDL_SensorType sensor, const SensorAxes &data, uint64_t nanoseconds) {
  if (sensor == SDL_SENSOR_ACCEL) {
    turn.lean(data, nanoseconds);
  } else if (sensor == SDL_SENSOR_GYRO) {
    const std::array<double, 2> more = turn.turn(data, nanoseconds);
    turned = {turned[0] + more[0], turned[1] + more[1]};
  }
}

void GyroAim::opened(SDL_Gamepad *pad) {
  if (!SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO)) {
    return;
  }
  lucent::info("pad", "{} has a gyroscope", SDL_GetGamepadName(pad));
  pads_.push_back({SDL_GetGamepadID(pad), {}});
  apply();
}

void GyroAim::closed(SDL_JoystickID pad) {
  std::erase_if(pads_, [pad](const Pad &each) {
    return each.id == pad;
  });
  if (lastPad_ == pad) {
    lastPad_.reset();
  }
}

void GyroAim::handle(const SDL_Event &event) {
  if (event.type == SDL_EVENT_GAMEPAD_SENSOR_UPDATE) {
    const auto pad = std::ranges::find(pads_, event.gsensor.which, &Pad::id);
    if (pad != pads_.end()) {
      const std::span data(event.gsensor.data);
      pad->gyro.sample(static_cast<SDL_SensorType>(event.gsensor.sensor),
                       {data[0], data[1], data[2]}, event.gsensor.sensor_timestamp);
    }
  } else if (event.type == SDL_EVENT_SENSOR_UPDATE) {
    SDL_Sensor *sensor = SDL_GetSensorFromID(event.sensor.which);
    if (std::ranges::find(sensors_, sensor) != sensors_.end()) {
      const std::span data(event.sensor.data);
      const SDL_DisplayID display = SDL_GetPrimaryDisplay();
      device_.sample(SDL_GetSensorType(sensor),
                     onScreen({data[0], data[1], data[2]},
                              SDL_GetCurrentDisplayOrientation(display),
                              SDL_GetNaturalDisplayOrientation(display)),
                     event.sensor.sensor_timestamp);
    }
  } else if (event.type == SDL_EVENT_WILL_ENTER_BACKGROUND) {
    away_ = true;
    apply();
  } else if (event.type == SDL_EVENT_DID_ENTER_FOREGROUND) {
    away_ = false;
    apply();
  }
}

void GyroAim::choose(const Choice &choice) {
  choice_ = choice;
  apply();
}

void GyroAim::listen(bool listening) {
  listening_ = listening;
  apply();
}

void GyroAim::apply() {
  const bool on = listening_ && choice_.on && !away_;
  for (const Pad &pad : pads_) {
    SDL_Gamepad *gamepad = SDL_GetGamepadFromID(pad.id);
    for (const SDL_SensorType sensor : kSensors) {
      if (SDL_GamepadHasSensor(gamepad, sensor) &&
          SDL_GamepadSensorEnabled(gamepad, sensor) != on &&
          !SDL_SetGamepadSensorEnabled(gamepad, sensor, on)) {
        lucent::warn("pad", "{}'s motion sensor: {}", SDL_GetGamepadName(gamepad), SDL_GetError());
      }
    }
  }
  if (on && ownDevice_) {
    openDevice();
  } else {
    closeDevice();
  }
}

void GyroAim::openDevice() {
  if (!sensors_.empty()) {
    return;
  }
  // It stays up with the app: SDL on Android ends its sensors' thread holding the lock that thread
  // takes for a reading, so a game closed as one came in never ended.
  if (SDL_WasInit(SDL_INIT_SENSOR) == 0 && !SDL_InitSubSystem(SDL_INIT_SENSOR)) {
    lucent::warn("pad", "the device's motion sensors: {}", SDL_GetError());
    // Asked once.
    ownDevice_ = false;
    return;
  }
  int count = 0;
  const std::unique_ptr<SDL_SensorID[], decltype(&SDL_free)> known(SDL_GetSensors(&count),
                                                                   SDL_free);
  const std::span ids(known.get(), known ? static_cast<size_t>(count) : 0);
  // The first of a kind is the device's usual one.
  for (const SDL_SensorType wanted : kSensors) {
    const auto id = std::ranges::find(ids, wanted, SDL_GetSensorTypeForID);
    SDL_Sensor *sensor = id != ids.end() ? SDL_OpenSensor(*id) : nullptr;
    if (sensor != nullptr) {
      sensors_.push_back(sensor);
    } else if (wanted == SDL_SENSOR_GYRO) {
      break;
    }
  }
  if (sensors_.empty()) {
    lucent::info("pad", "the device has no gyroscope");
    ownDevice_ = false;
    return;
  }
  lucent::info("pad", "the device's gyroscope is on");
}

void GyroAim::closeDevice() {
  if (sensors_.empty()) {
    return;
  }
  for (SDL_Sensor *sensor : std::exchange(sensors_, {})) {
    SDL_CloseSensor(sensor);
  }
}

GyroAim::Gyro *GyroAim::inUse(bool byTouch) {
  if (!byTouch && !pads_.empty()) {
    const auto pad = lastPad_ ? std::ranges::find(pads_, *lastPad_, &Pad::id) : pads_.begin();
    if (pad != pads_.end()) {
      return &pad->gyro;
    }
  }
  return &device_;
}

std::array<double, 2> GyroAim::takeTurn(bool byTouch) {
  const std::array<double, 2> turned = inUse(byTouch)->turned;
  for (Pad &pad : pads_) {
    pad.gyro.turned = {};
  }
  device_.turned = {};
  const double down = choice_.inverted ? -choice_.scale : choice_.scale;
  return {turned[0] * choice_.scale, turned[1] * down};
}

} // namespace z3d::app
