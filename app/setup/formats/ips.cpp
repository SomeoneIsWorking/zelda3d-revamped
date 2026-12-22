#include "formats/ips.hpp"

#include <algorithm>
#include <stdexcept>

namespace z3d::setup::ips {
namespace {

constexpr std::array<uint8_t, 5> kMagic{'P', 'A', 'T', 'C', 'H'};
constexpr std::array<uint8_t, 3> kEnd{'E', 'O', 'F'};
// The end marker's bytes as an offset.
constexpr uint32_t kEndOffset = 0x454F46;
constexpr size_t kLongest = 0xFFFF;

uint32_t bigEndian(View data, size_t at, size_t size) {
  uint32_t value = 0;
  for (const uint8_t byte : slice(data, at, size)) {
    value = (value << 8U) | byte;
  }
  return value;
}

void appendBigEndian(Bytes &out, uint32_t value, uint32_t size) {
  for (uint32_t byte = size; byte-- != 0;) {
    out.push_back(static_cast<uint8_t>(value >> (byte * 8U)));
  }
}

} // namespace

std::vector<Record> parse(View patch) {
  if (read<std::array<uint8_t, 5>>(patch, 0) != kMagic) {
    throw std::runtime_error("not an IPS patch");
  }
  std::vector<Record> records;
  size_t at = kMagic.size();
  while (read<std::array<uint8_t, 3>>(patch, at) != kEnd) {
    const uint32_t offset = bigEndian(patch, at, 3);
    const uint32_t size = bigEndian(patch, at + 3, 2);
    at += 5;
    if (size != 0) {
      const View data = slice(patch, at, size);
      records.push_back({offset, Bytes(data.begin(), data.end())});
      at += size;
      continue;
    }
    records.push_back({offset, Bytes(bigEndian(patch, at, 2), read<uint8_t>(patch, at + 2))});
    at += 3;
  }
  return records;
}

Bytes apply(View patch, View code) {
  Bytes out(code.begin(), code.end());
  for (const auto &[offset, data] : parse(patch)) {
    out.resize(std::max(out.size(), offset + data.size()));
    std::copy(data.begin(), data.end(), out.begin() + offset);
  }
  return out;
}

Bytes build(std::span<const Record> records) {
  Bytes out(kMagic.begin(), kMagic.end());
  for (const auto &[first, data] : records) {
    for (size_t start = 0; start < data.size(); start += kLongest) {
      const View chunk = View(data).subspan(start, std::min(kLongest, data.size() - start));
      const size_t offset = first + start;
      if (offset >= 1U << 24U) {
        throw std::runtime_error("ips: offset " + std::to_string(offset) + " is past 24 bits");
      }
      if (offset == kEndOffset) {
        throw std::runtime_error("ips: an offset reads as the end marker");
      }
      appendBigEndian(out, static_cast<uint32_t>(offset), 3);
      appendBigEndian(out, static_cast<uint32_t>(chunk.size()), 2);
      out.insert(out.end(), chunk.begin(), chunk.end());
    }
  }
  out.insert(out.end(), kEnd.begin(), kEnd.end());
  return out;
}

} // namespace z3d::setup::ips
