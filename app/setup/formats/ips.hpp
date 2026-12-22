// IPS patches as used for a 3DS code.bin: 24-bit offsets, runs of one byte, no truncation.
#pragma once

#include "base/bytes.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace z3d::setup::ips {

struct Record {
  uint32_t offset = 0;
  Bytes data;
};

[[nodiscard]] std::vector<Record> parse(View patch);
// The code with a patch's records written, longer where they reach past its end.
[[nodiscard]] Bytes apply(std::span<const Record> records, View code);
[[nodiscard]] Bytes build(std::span<const Record> records);

} // namespace z3d::setup::ips
