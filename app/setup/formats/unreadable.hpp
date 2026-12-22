// An archive the setup does not open: the player is asked to unpack it.
#pragma once

#include <stdexcept>

namespace z3d::setup {

struct Unreadable : std::runtime_error {
  using std::runtime_error::runtime_error;
};

} // namespace z3d::setup
