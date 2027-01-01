#include "debug_channel.hpp"

#include <lucent/log.h>

#include <sstream>
#include <stdexcept>
#include <utility>

namespace z3d::app {

using lucent::http::Response;

DebugChannel::DebugChannel(uint16_t port)
    : server_({.port = port}, [this](const lucent::http::Request &request) {
        return serve(request);
      }) {
  if (!server_.start()) {
    throw std::runtime_error("debug channel: port " + std::to_string(port) + " is taken");
  }
  lucent::info("debug", "debug channel: listening on port {}", server_.port());
}

DebugChannel::~DebugChannel() {
  {
    const std::lock_guard lock(mutex_);
    closing_ = true;
  }
  changed_.notify_all();
  server_.stop();
}

Response DebugChannel::serve(const lucent::http::Request &request) {
  if (request.method != "POST") {
    return Response::text(405, "Method Not Allowed", "POST commands, one a line\n");
  }
  const std::lock_guard turn(turn_);
  std::unique_lock lock(mutex_);
  asked_ = request.body;
  changed_.wait(lock, [this] {
    return answered_ || closing_;
  });
  if (!answered_) {
    return Response::text(503, "Service Unavailable", "the game was left\n");
  }
  Response response = Response::text(200, "OK", std::move(*answered_));
  answered_.reset();
  return response;
}

void DebugChannel::answer(const std::function<std::string(const std::string &line)> &execute) {
  std::optional<std::string> asked;
  {
    const std::lock_guard lock(mutex_);
    asked = std::exchange(asked_, std::nullopt);
  }
  if (!asked) {
    return;
  }
  std::istringstream lines(*asked);
  std::string replies;
  for (std::string line; std::getline(lines, line);) {
    replies += execute(line) + '\n';
  }
  {
    const std::lock_guard lock(mutex_);
    answered_ = std::move(replies);
  }
  changed_.notify_all();
}

} // namespace z3d::app
