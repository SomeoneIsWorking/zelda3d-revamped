#include "display_loss.hpp"

#include <SDL3/SDL_loadso.h>
#include <lucent/log.h>

#include <poll.h>
#include <unistd.h>

#include <array>
#include <cstdlib>

namespace z3d::app {
namespace {

// The app's own way out: its last frame, its options and its log.
constexpr int kQuitMilliseconds = 3000;

// The libraries' types, whose headers this does without: SDL loads the libraries itself.
using XLossHandler = int (*)(void *display);
using XSetLossHandler = XLossHandler (*)(XLossHandler handler);
using WaylandDisplayFd = int (*)(void *display);

struct Symbol {
  const char *library;
  const char *name;
};

template <typename Function> Function libraryFunction(const Symbol &symbol) {
  // Loaded once in the process, whoever asks, and kept.
  SDL_SharedObject *object = SDL_LoadObject(symbol.library);
  return object == nullptr ? nullptr
                           : reinterpret_cast<Function>(SDL_LoadFunction(object, symbol.name));
}

// Nothing of the window can be taken down in order: every call on the display fails or waits.
[[noreturn]] void end() {
  lucent::warn("z3d", "the display is gone, ending");
  std::_Exit(EXIT_SUCCESS);
}

// Called by the thread that found the connection dead.
int xGone(void * /*display*/) {
  end();
}

} // namespace

DisplayLoss::~DisplayLoss() {
  if (stop_ >= 0) {
    close(stop_);
  }
  if (thread_.joinable()) {
    thread_.join();
  }
}

void DisplayLoss::watch(void *waylandDisplay) {
  if (const auto set = libraryFunction<XSetLossHandler>(
          {.library = "libX11.so.6", .name = "XSetIOErrorHandler"})) {
    set(xGone);
  }
  if (waylandDisplay != nullptr) {
    watchWayland(waylandDisplay);
  }
}

void DisplayLoss::watchWayland(void *display) {
  const auto fdOf = libraryFunction<WaylandDisplayFd>(
      {.library = "libwayland-client.so.0", .name = "wl_display_get_fd"});
  std::array<int, 2> stop{};
  if (thread_.joinable() || fdOf == nullptr || pipe(stop.data()) != 0) {
    return;
  }
  stop_ = stop[1];
  thread_ = std::thread([connection = fdOf(display), stopped = stop[0]] {
    // No event asked for: poll returns for the other end's going alone, a negative file is skipped.
    std::array<pollfd, 2> ends{{{.fd = stopped, .events = 0, .revents = 0},
                                {.fd = connection, .events = 0, .revents = 0}}};
    while (ends[0].revents == 0 && ends[1].revents == 0) {
      poll(ends.data(), ends.size(), -1);
    }
    if (ends[0].revents == 0) {
      ends[1].fd = -1;
      poll(ends.data(), ends.size(), kQuitMilliseconds);
      if (ends[0].revents == 0) {
        end();
      }
    }
    close(stopped);
  });
}

} // namespace z3d::app
