// The input tests' gamepad and fingers, driven over a loopback HTTP channel (docs/app.md, "Input
// tests"): an SDL virtual Xbox 360 pad that only this process sees, which PadInput opens like any
// pad, and SDL's own finger events, as a touch screen's driver posts them.
#pragma once

#include <lucent/http.h>

#include <mutex>
#include <vector>

struct SDL_Joystick;

namespace z3d::app {

class TestPad {
public:
  // Listens on a free loopback port and logs it; SDL's gamepads are initialised (GameWindow).
  TestPad();
  ~TestPad();
  TestPad(const TestPad &) = delete;
  TestPad &operator=(const TestPad &) = delete;
  TestPad(TestPad &&) = delete;
  TestPad &operator=(TestPad &&) = delete;

private:
  // POST /attach, /button?name=<SDL button>&down=0|1, /axis?name=<SDL axis>&value=<int16>;
  // /finger?id=<n>&phase=down|move|up|cancel&x=<share>&y=<share>, shares of the window in
  // hundred-thousandths, which needs no pad.
  lucent::http::Response serve(const lucent::http::Request &request);
  lucent::http::Response attach();
  static lucent::http::Response finger(const std::vector<lucent::http::FormField> &fields);

  std::mutex mutex_;
  SDL_Joystick *joystick_ = nullptr;
  // Last, so its threads stop before the pad goes.
  lucent::http::Server server_;
};

} // namespace z3d::app
