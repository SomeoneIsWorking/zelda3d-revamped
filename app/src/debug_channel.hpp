// The harness's commands (repl.hpp) for a game being played: a loopback HTTP channel, which adb
// forwards from a phone (docs/app.md, "Debug channel").
#pragma once

#include <lucent/http.h>

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>

namespace z3d::app {

// POST / with a command a line; answered with a reply a line once the game's loop has run them.
class DebugChannel {
public:
  // Throws when the port is taken.
  explicit DebugChannel(uint16_t port);
  ~DebugChannel();
  DebugChannel(const DebugChannel &) = delete;
  DebugChannel &operator=(const DebugChannel &) = delete;
  DebugChannel(DebugChannel &&) = delete;
  DebugChannel &operator=(DebugChannel &&) = delete;

  // Between two frames, on the game's thread: runs what was asked since the last call.
  void answer(const std::function<std::string(const std::string &line)> &execute);

private:
  lucent::http::Response serve(const lucent::http::Request &request);

  std::mutex mutex_;
  std::condition_variable changed_;
  std::optional<std::string> asked_;
  std::optional<std::string> answered_;
  bool closing_ = false;
  // One request at a time.
  std::mutex turn_;
  // Last, so its threads stop before the rest goes.
  lucent::http::Server server_;
};

} // namespace z3d::app
