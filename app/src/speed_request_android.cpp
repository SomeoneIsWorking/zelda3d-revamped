// Android's performance hints, from version 13 on: taken from the system's library as the app runs,
// which older versions start without.
#include "speed_request.hpp"

#include <dlfcn.h>
#include <lucent/log.h>
#include <unistd.h>

#include <array>
#include <cstdint>
#include <ctime>

namespace z3d::app {
namespace {

// A game's tick makes two pictures, one with its own work and one in between, so they count
// together.
constexpr uint32_t kPicturesTogether = 2;
// Of the 33 ms they have, what the thread may work: the rest is the driver's and the screen's.
constexpr int64_t kTarget = 22'000'000;
constexpr int64_t kSecond = 1'000'000'000;

using Manager = void *(*)();
using Create = void *(*)(void *manager, const int32_t *threads, size_t count, int64_t target);
using Report = int (*)(void *session, int64_t worked);
using Close = void (*)(void *session);

struct Hints {
  Manager manager = nullptr;
  Create create = nullptr;
  Report report = nullptr;
  Close close = nullptr;
};

const Hints &hints() {
  static const Hints found = [] {
    void *const library = dlopen("libandroid.so", RTLD_NOW);
    const auto named = [library](const char *name) {
      return library != nullptr ? dlsym(library, name) : nullptr;
    };
    return Hints{
        .manager = reinterpret_cast<Manager>(named("APerformanceHint_getManager")),
        .create = reinterpret_cast<Create>(named("APerformanceHint_createSession")),
        .report = reinterpret_cast<Report>(named("APerformanceHint_reportActualWorkDuration")),
        .close = reinterpret_cast<Close>(named("APerformanceHint_closeSession")),
    };
  }();
  return found;
}

// The thread's own processor time, its waits for the next picture left out.
int64_t processorTime() {
  timespec now{};
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now);
  return static_cast<int64_t>(now.tv_sec) * kSecond + now.tv_nsec;
}

} // namespace

struct SpeedRequest::Session {
  void *handle = nullptr;
  int64_t worked = processorTime();
  uint32_t pictures = 0;
};

SpeedRequest::SpeedRequest() {
  const Hints &to = hints();
  void *const manager =
      to.manager != nullptr && to.create != nullptr && to.report != nullptr && to.close != nullptr
          ? to.manager()
          : nullptr;
  if (manager != nullptr) {
    const std::array<int32_t, 1> threads{gettid()};
    void *const handle = to.create(manager, threads.data(), threads.size(), kTarget);
    if (handle != nullptr) {
      session_ = std::make_unique<Session>(Session{.handle = handle});
    }
  }
  lucent::info("z3d", "the system is told of the game's pace: {}", session_ != nullptr);
}

SpeedRequest::~SpeedRequest() {
  if (session_) {
    hints().close(session_->handle);
  }
}

void SpeedRequest::shown() {
  if (!session_ || ++session_->pictures < kPicturesTogether) {
    return;
  }
  session_->pictures = 0;
  const int64_t now = processorTime();
  if (now > session_->worked) {
    (void)hints().report(session_->handle, now - session_->worked);
  }
  session_->worked = now;
}

} // namespace z3d::app
