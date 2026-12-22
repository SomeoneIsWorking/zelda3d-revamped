// Whole numbers divided downwards.
#pragma once

#include <cstdint>

namespace z3d::setup {

// The quotient rounded towards minus infinity, as a shift of a negative number right rounds it.
[[nodiscard]] constexpr int64_t floorDiv(int64_t a, int64_t b) {
  return a / b - (a % b < 0 ? 1 : 0);
}

} // namespace z3d::setup
