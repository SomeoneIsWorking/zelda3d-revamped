// The input tests' gamepad and fingers, driven over a loopback HTTP channel (docs/app.md, "Input
// tests"): an SDL virtual Xbox 360 pad that only this process sees, which PadInput opens like any
// pad, and SDL's own finger events, as a touch screen's driver posts them.
#pragma once

#include <lucent/http.h>

#include <atomic>
#include <cstdint>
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
  // POST /attach[?held=<SDL button>] (down since before the app sees the pad), /button?name=<SDL
  // button>&down=0|1, /axis?name=<SDL axis>&value=<int16>. A change is answered once the app's loop
  // has read it, so a press ends no sooner than the app has seen it begin, however long the loop
  // stalls. /finger?id=<n>&phase=down|move|up|cancel&x=<share>&y=<share>, shares of the window in
  // hundred-thousandths, needs no pad.
  lucent::http::Response serve(const lucent::http::Request &request);
  lucent::http::Response attach(const std::string &held);
  static lucent::http::Response finger(const std::vector<lucent::http::FormField> &fields);
  // Waits until SDL's next read of the pad.
  void awaitRead();

  std::mutex mutex_;
  SDL_Joystick *joystick_ = nullptr;
  // SDL's reads of the pad so far, and one more as the pad closes, so no request waits on.
  std::atomic<uint32_t> reads_ = 0;
  std::atomic<bool> closing_ = false;
  // Last, so its threads stop before the pad goes.
  lucent::http::Server server_;
};

} // namespace z3d::app
