// A zero-ended string in a file.
#pragma once

#include "base/bytes.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace z3d::setup {

[[nodiscard]] inline std::string cString(View data, size_t at) {
  const View rest = data.subspan(std::min(at, data.size()));
  const auto end = std::find(rest.begin(), rest.end(), uint8_t{0});
  if (end == rest.end()) {
    throw std::runtime_error("a string at " + std::to_string(at) + " does not end");
  }
  return {rest.begin(), end};
}

} // namespace z3d::setup
