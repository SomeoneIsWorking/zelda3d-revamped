// The rounded division of the operations: every one of them divides by 255 this way.
#pragma once

#include <cstdint>

namespace z3d::setup {

[[nodiscard]] constexpr uint32_t over255(uint32_t value) {
  return ((value >> 8) + value) >> 8;
}

[[nodiscard]] constexpr uint8_t times255(uint32_t a, uint32_t b) {
  return static_cast<uint8_t>(over255(a * b + 128));
}

// `under` at a mask of 0, `over` at 255.
[[nodiscard]] constexpr uint8_t mixed(uint32_t mask, uint32_t under, uint32_t over) {
  return static_cast<uint8_t>(over255(under * (255 - mask) + over * mask + 128));
}

} // namespace z3d::setup
