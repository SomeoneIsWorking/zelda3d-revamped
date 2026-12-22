// What stops a setup that the player can put right: a wrong dump, a missing download.
#pragma once

#include <stdexcept>

namespace z3d::setup {

// Its words are the player's, on lines of their own; anything else thrown is a defect.
struct Refused : std::runtime_error {
  using std::runtime_error::runtime_error;
};

} // namespace z3d::setup
