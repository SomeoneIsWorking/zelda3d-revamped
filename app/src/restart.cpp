#include "restart.hpp"

#include <SDL3/SDL.h>
#include <lucent/log.h>

#include <span>
#include <string>
#include <vector>

#ifndef _WIN32
#include <cerrno>
#include <cstring>
#include <unistd.h>
#endif

namespace z3d::app::restart {
namespace {

bool wanted = false;

} // namespace

void whenClosed() {
  wanted = true;
}

bool asked() {
  return wanted;
}

int now(int argc, char **argv) {
  const std::span<char *> given(argv, static_cast<size_t>(argc));
#ifdef _WIN32
  // SDL's main hands the arguments over in UTF-8, as its processes take them.
  std::vector<const char *> args(given.begin(), given.end());
  args.push_back(nullptr);
  SDL_Process *process = SDL_CreateProcess(args.data(), false);
  if (process == nullptr) {
    lucent::error("z3d", "starting again: {}", SDL_GetError());
    return 1;
  }
  // The handle alone; the process goes on.
  SDL_DestroyProcess(process);
  return 0;
#else
  std::vector<char *> args(given.begin(), given.end());
  args.push_back(nullptr);
#ifdef __linux__
  execv("/proc/self/exe", args.data());
#else
  execvp(args.front(), args.data());
#endif
  lucent::error("z3d", "starting again: {}", std::strerror(errno));
  return 1;
#endif
}

} // namespace z3d::app::restart
