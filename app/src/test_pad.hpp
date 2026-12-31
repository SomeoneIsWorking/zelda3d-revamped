// The input tests' gamepad and fingers, driven over a loopback HTTP channel (docs/app.md, "Input
// tests"): an SDL virtual Xbox 360 or PS5 pad that only this process sees, which PadInput opens
// like any pad, and SDL's own finger events, as a touch screen's driver posts them.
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
  // POST /attach[?held=<SDL button>][&gyro=1][&playstation=1] (down since before the app sees the
  // pad; with a gyroscope and an accelerometer), /button?name=<SDL button>&down=0|1,
  // /axis?name=<SDL axis>&value=<int16>. A change is answered once the app's loop has read it, so a
  // press ends no sooner than the app has seen it begin, however long the loop stalls.
  // /finger?id=<n>&phase=down|move|up|cancel&x=<share>&y=<share>, shares of the window in
  // hundred-thousandths, needs no pad. /turn?x=<rate>&y=<rate>&z=<rate>&lean=<degrees>&ms=<time>:
  // the pad's gyroscope reads these thousandths of a degree a second for that long, the pad held
  // with its far edge raised by `lean`; answered once it is over. /app?away=0|1: the app is left as
  // on Android, or come back to; needs no pad, and is answered once the app has dealt with it.
  lucent::http::Response serve(const lucent::http::Request &request);
  lucent::http::Response attach(const std::string &held, bool gyro, bool playStation);
  lucent::http::Response turn(const std::vector<lucent::http::FormField> &fields);
  static lucent::http::Response finger(const std::vector<lucent::http::FormField> &fields);
  static lucent::http::Response app(bool away);
  // Waits until SDL's next read of the pad.
  void awaitRead();

  std::mutex mutex_;
  SDL_Joystick *joystick_ = nullptr;
  // The motion sensors' clock, in nanoseconds: it runs while they are sampled.
  uint64_t sensorClock_ = 0;
  // SDL's reads of the pad so far, and one more as the pad closes, so no request waits on.
  std::atomic<uint32_t> reads_ = 0;
  std::atomic<bool> closing_ = false;
  // Last, so its threads stop before the pad goes.
  lucent::http::Server server_;
};

} // namespace z3d::app
