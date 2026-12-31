#include "test_pad.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_sensor.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace z3d::app {
namespace {

// An Xbox 360 pad's IDs, so the pad reads as the common one it stands for, and a DualSense's.
struct PadId {
  uint16_t vendor;
  uint16_t product;
};
constexpr PadId kXbox{0x045E, 0x028E};
constexpr PadId kPlayStation{0x054C, 0x0CE6};
// SDL's gamepad buttons up to the D-pad: the virtual pad's mapping numbers its buttons in this
// order, so a button's index is its SDL_GamepadButton.
constexpr int kButtons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
// The motion sensors' samples: this many a second, one each of these milliseconds.
constexpr float kSensorRate = 250.0F;
constexpr int kSensorMs = 4;
constexpr std::array kSensors{SDL_VirtualJoystickSensorDesc{SDL_SENSOR_GYRO, kSensorRate},
                              SDL_VirtualJoystickSensorDesc{SDL_SENSOR_ACCEL, kSensorRate}};

using lucent::http::Response;

Response refused(std::string reason) {
  return Response::text(400, "Bad Request", std::move(reason) + "\n");
}

std::optional<std::string> field(const std::vector<lucent::http::FormField> &fields,
                                 std::string_view name) {
  for (const lucent::http::FormField &each : fields) {
    if (each.name == name) {
      return each.value;
    }
  }
  return std::nullopt;
}

std::optional<int> integer(const std::optional<std::string> &text) {
  if (!text) {
    return std::nullopt;
  }
  int value = 0;
  const auto [end, error] = std::from_chars(text->data(), text->data() + text->size(), value);
  if (error != std::errc() || end != text->data() + text->size()) {
    return std::nullopt;
  }
  return value;
}

// What SDL tells of an app that Android puts in the background, and brings back.
constexpr SDL_EventType kLeft = SDL_EVENT_WILL_ENTER_BACKGROUND;
constexpr SDL_EventType kBack = SDL_EVENT_DID_ENTER_FOREGROUND;

// SDL's call at each read of the pad, before it takes the state set so far. SDL_SetJoystickVirtual*
// wait for a read under way, so the first call after one of them reads what it set.
void SDLCALL countRead(void *reads) {
  auto &count = *static_cast<std::atomic<uint32_t> *>(reads);
  ++count;
  count.notify_all();
}

} // namespace

TestPad::TestPad()
    : server_({}, [this](const lucent::http::Request &request) {
        return serve(request);
      }) {
  if (!server_.start()) {
    throw std::runtime_error("test pad: no loopback port to listen on");
  }
  lucent::info("pad", "test pad: listening on port {}", server_.port());
}

TestPad::~TestPad() {
  closing_ = true;
  countRead(&reads_);
  server_.stop();
  if (joystick_ != nullptr) {
    const SDL_JoystickID id = SDL_GetJoystickID(joystick_);
    SDL_CloseJoystick(joystick_);
    SDL_DetachVirtualJoystick(id);
  }
}

Response TestPad::attach(const std::string &held, bool gyro, bool playStation) {
  if (joystick_ != nullptr) {
    return Response::text(409, "Conflict", "attached already\n");
  }
  const SDL_GamepadButton button = SDL_GetGamepadButtonFromString(held.c_str());
  if (!held.empty() && (button == SDL_GAMEPAD_BUTTON_INVALID || button >= kButtons)) {
    return refused("attach's held wants an SDL button");
  }
  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  const PadId &ids = playStation ? kPlayStation : kXbox;
  desc.vendor_id = ids.vendor;
  desc.product_id = ids.product;
  desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
  desc.nbuttons = kButtons;
  desc.name = "z3d input test pad";
  desc.userdata = &reads_;
  desc.Update = countRead;
  if (gyro) {
    desc.nsensors = kSensors.size();
    desc.sensors = kSensors.data();
  }
  // The app opens the pad once the joysticks are unlocked, so it finds the held button down.
  SDL_LockJoysticks();
  const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
  joystick_ = id == 0 ? nullptr : SDL_OpenJoystick(id);
  const std::string error = SDL_GetError();
  if (joystick_ != nullptr && !held.empty()) {
    SDL_SetJoystickVirtualButton(joystick_, button, true);
  }
  SDL_UnlockJoysticks();
  if (joystick_ == nullptr) {
    if (id != 0) {
      SDL_DetachVirtualJoystick(id);
    }
    return Response::text(500, "Internal Server Error", error + "\n");
  }
  lucent::info("pad", "test pad: attached as joystick {}", id);
  return Response::text(200, "OK", "ok\n");
}

void TestPad::awaitRead() {
  // Taken before closing_ is looked at: closing changes both, in the other order.
  const uint32_t before = reads_.load();
  if (!closing_) {
    reads_.wait(before);
  }
}

Response TestPad::finger(const std::vector<lucent::http::FormField> &fields) {
  static constexpr std::array kPhases{
      std::pair{std::string_view("down"), SDL_EVENT_FINGER_DOWN},
      std::pair{std::string_view("move"), SDL_EVENT_FINGER_MOTION},
      std::pair{std::string_view("up"), SDL_EVENT_FINGER_UP},
      std::pair{std::string_view("cancel"), SDL_EVENT_FINGER_CANCELED}};
  constexpr float kWhole = 100000.0F;
  const std::optional<int> id = integer(field(fields, "id"));
  const std::optional<int> x = integer(field(fields, "x"));
  const std::optional<int> y = integer(field(fields, "y"));
  const std::string named = field(fields, "phase").value_or("");
  const auto *phase = std::ranges::find(kPhases, std::string_view(named),
                                        &std::pair<std::string_view, SDL_EventType>::first);
  if (!id || *id <= 0 || !x || !y || phase == kPhases.end()) {
    return refused("finger wants id=1.., phase=down|move|up|cancel, x and y");
  }
  SDL_Event event{};
  event.type = phase->second;
  event.tfinger.touchID = 1;
  event.tfinger.fingerID = static_cast<SDL_FingerID>(*id);
  event.tfinger.x = static_cast<float>(*x) / kWhole;
  event.tfinger.y = static_cast<float>(*y) / kWhole;
  event.tfinger.pressure = 1.0F;
  if (!SDL_PushEvent(&event)) {
    return Response::text(500, "Internal Server Error", std::string(SDL_GetError()) + "\n");
  }
  return Response::text(200, "OK", "ok\n");
}

Response TestPad::app(bool away) {
  // On the thread that pumps the events, as Android's own are told.
  const bool told = SDL_RunOnMainThread(
      [](void *type) {
        SDL_Event event{};
        event.type = *static_cast<const SDL_EventType *>(type);
        SDL_PushEvent(&event);
      },
      const_cast<SDL_EventType *>(away ? &kLeft : &kBack), true);
  return told ? Response::text(200, "OK", "ok\n")
              : Response::text(500, "Internal Server Error", std::string(SDL_GetError()) + "\n");
}

Response TestPad::turn(const std::vector<lucent::http::FormField> &fields) {
  constexpr float kRadians = std::numbers::pi_v<float> / 180.0F;
  constexpr float kThousandth = 0.001F * kRadians;
  const std::optional<int> x = integer(field(fields, "x"));
  const std::optional<int> y = integer(field(fields, "y"));
  const std::optional<int> z = integer(field(fields, "z"));
  const std::optional<int> lean = integer(field(fields, "lean"));
  const std::optional<int> ms = integer(field(fields, "ms"));
  if (!x || !y || !z || !lean || !ms || *ms < 0) {
    return refused("turn wants x, y, z, lean and ms=0..");
  }
  const std::array rate{static_cast<float>(*x) * kThousandth, static_cast<float>(*y) * kThousandth,
                        static_cast<float>(*z) * kThousandth};
  const float raised = static_cast<float>(*lean) * kRadians;
  const std::array pull{0.0F, SDL_STANDARD_GRAVITY * std::cos(raised),
                        -SDL_STANDARD_GRAVITY * std::sin(raised)};
  for (int left = *ms; left > 0 && !closing_; left -= kSensorMs) {
    sensorClock_ += SDL_MS_TO_NS(kSensorMs);
    SDL_SendJoystickVirtualSensorData(joystick_, SDL_SENSOR_ACCEL, sensorClock_, pull.data(),
                                      static_cast<int>(pull.size()));
    SDL_SendJoystickVirtualSensorData(joystick_, SDL_SENSOR_GYRO, sensorClock_, rate.data(),
                                      static_cast<int>(rate.size()));
    std::this_thread::sleep_for(std::chrono::milliseconds(kSensorMs));
  }
  awaitRead();
  return Response::text(200, "OK", "ok\n");
}

Response TestPad::serve(const lucent::http::Request &request) {
  if (request.method != "POST") {
    return Response::text(405, "Method Not Allowed", "POST only\n");
  }
  std::vector<lucent::http::FormField> fields;
  std::string error;
  if (!lucent::http::parse_form_urlencoded(request.query(), fields, error)) {
    return refused(error);
  }
  const std::lock_guard lock(mutex_);
  const std::string_view path = request.path();
  if (path == "/attach") {
    return attach(field(fields, "held").value_or(""), field(fields, "gyro") == "1",
                  field(fields, "playstation") == "1");
  }
  if (path == "/finger") {
    return finger(fields);
  }
  if (path == "/app") {
    return app(field(fields, "away") == "1");
  }
  if (joystick_ == nullptr) {
    return Response::text(409, "Conflict", "not attached\n");
  }
  if (path == "/turn") {
    return turn(fields);
  }
  const std::string name = field(fields, "name").value_or("");
  if (path == "/button") {
    const SDL_GamepadButton button = SDL_GetGamepadButtonFromString(name.c_str());
    const std::optional<int> down = integer(field(fields, "down"));
    if (button == SDL_GAMEPAD_BUTTON_INVALID || button >= kButtons || !down ||
        (*down != 0 && *down != 1)) {
      return refused("button wants name=<SDL button> and down=0|1");
    }
    SDL_SetJoystickVirtualButton(joystick_, button, *down == 1);
    awaitRead();
    return Response::text(200, "OK", "ok\n");
  }
  if (path == "/axis") {
    const SDL_GamepadAxis axis = SDL_GetGamepadAxisFromString(name.c_str());
    const std::optional<int> value = integer(field(fields, "value"));
    if (axis == SDL_GAMEPAD_AXIS_INVALID || !value ||
        *value < std::numeric_limits<int16_t>::min() ||
        *value > std::numeric_limits<int16_t>::max()) {
      return refused("axis wants name=<SDL axis> and value=-32768..32767");
    }
    SDL_SetJoystickVirtualAxis(joystick_, axis, static_cast<int16_t>(*value));
    awaitRead();
    return Response::text(200, "OK", "ok\n");
  }
  return Response::text(404, "Not Found", "no such command\n");
}

} // namespace z3d::app
