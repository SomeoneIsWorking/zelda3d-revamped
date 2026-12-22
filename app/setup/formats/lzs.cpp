#include "formats/lzs.hpp"

#include <algorithm>

namespace z3d::setup::lzs {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'L', 'z', 'S', 1};
constexpr size_t kUnpackedSize = 0x08;
constexpr size_t kHeader = 0x10;
constexpr size_t kWindow = 4096;
constexpr size_t kLongest = 18;
constexpr size_t kShortest = 3;

} // namespace

Bytes unpacked(View data) {
  if (data.size() < kMagic.size() || !std::equal(kMagic.begin(), kMagic.end(), data.begin())) {
    return {data.begin(), data.end()};
  }
  const size_t size = read<uint32_t>(data, kUnpackedSize);
  Bytes out;
  out.reserve(size + kLongest);
  std::array<uint8_t, kWindow> window{};
  size_t write = kWindow - kLongest;
  const auto put = [&](uint8_t value) {
    window[write] = value;
    write = (write + 1) % kWindow;
    out.push_back(value);
  };
  size_t at = kHeader;
  while (out.size() < size) {
    const auto flags = read<uint8_t>(data, at++);
    for (uint32_t bit = 0; bit < 8 && out.size() < size; ++bit) {
      if ((flags & (1U << bit)) != 0) {
        put(read<uint8_t>(data, at++));
        continue;
      }
      const auto pair = read<std::array<uint8_t, 2>>(data, at);
      at += 2;
      size_t from = pair[0] | ((pair[1] & 0xF0U) << 4U);
      for (size_t left = (pair[1] & 0x0FU) + kShortest; left != 0; --left) {
        put(window[from]);
        from = (from + 1) % kWindow;
      }
    }
  }
  out.resize(size);
  return out;
}

} // namespace z3d::setup::lzs
