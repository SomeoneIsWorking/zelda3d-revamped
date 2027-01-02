// What the system is told of the game's pace, so that it runs the game's thread on a core and at a
// clock that keep up: Android slows a thread down that waits between its pictures, and is late to
// see that it no longer makes them in time. Elsewhere nothing needs telling.
#pragma once

#include <memory>

namespace z3d::app {

class SpeedRequest {
public:
  // Made on the thread it speaks for, which alone calls it.
  SpeedRequest();
  ~SpeedRequest();
  SpeedRequest(const SpeedRequest &) = delete;
  SpeedRequest &operator=(const SpeedRequest &) = delete;
  SpeedRequest(SpeedRequest &&) = delete;
  SpeedRequest &operator=(SpeedRequest &&) = delete;

  // After each picture shown.
  void shown();

private:
  struct Session;
  // Null where the system has no such thing.
  std::unique_ptr<Session> session_;
};

} // namespace z3d::app
