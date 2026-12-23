#include "x11_loss.hpp"

#include <SDL3/SDL_loadso.h>
#include <lucent/log.h>

#include <cstdlib>

namespace z3d::app {
namespace {

// Xlib's types, whose header this does without: SDL loads the library itself.
using LossHandler = int (*)(void *display);
using SetLossHandler = LossHandler (*)(LossHandler handler);

// Called by the thread that found the connection dead. Xlib allows no further call on the display,
// so nothing of the window can be taken down in order.
int gone(void * /*display*/) {
  lucent::warn("z3d", "the display is gone, ending");
  std::_Exit(EXIT_SUCCESS);
}

} // namespace

void endWithXServer() {
  // Loaded once in the process, whoever asks, and kept.
  SDL_SharedObject *xlib = SDL_LoadObject("libX11.so.6");
  if (xlib == nullptr) {
    return;
  }
  const auto set = reinterpret_cast<SetLossHandler>(SDL_LoadFunction(xlib, "XSetIOErrorHandler"));
  if (set != nullptr) {
    set(gone);
  }
}

} // namespace z3d::app
