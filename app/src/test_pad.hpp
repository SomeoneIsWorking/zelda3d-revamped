// The input tests' gamepad: an SDL virtual Xbox 360 pad that only this process sees, made and
// driven over a loopback HTTP channel (docs/app.md, "Input tests"). PadInput opens it like any pad.
#pragma once

#include <lucent/http.h>

#include <atomic>
#include <cstdint>
#include <mutex>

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
  // stalls.
  lucent::http::Response serve(const lucent::http::Request &request);
  lucent::http::Response attach(const std::string &held);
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
