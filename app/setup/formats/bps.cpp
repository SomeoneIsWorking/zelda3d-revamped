#include "formats/bps.hpp"

#include <zlib.h>

#include <algorithm>
#include <stdexcept>

namespace z3d::setup::bps {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'B', 'P', 'S', '1'};
// The source's, the target's and the patch's own CRC-32.
constexpr size_t kFooter = 12;

uint32_t crc(View data) {
  return static_cast<uint32_t>(crc32_z(0, data.data(), data.size()));
}

class Reader {
public:
  explicit Reader(View data) : data_(data) {
  }
  [[nodiscard]] bool done() const {
    return at_ >= data_.size();
  }
  // Seven bits a byte from the low end, the last byte marked, and one more for each byte before it.
  size_t number() {
    size_t value = 0;
    for (uint32_t shift = 0; shift < 64; shift += 7) {
      const auto byte = read<uint8_t>(data_, at_++);
      value += static_cast<size_t>(byte & 0x7FU) << shift;
      if ((byte & 0x80U) != 0) {
        return value;
      }
      value += size_t{1} << (shift + 7);
    }
    throw std::runtime_error("bps: a number does not end");
  }
  View take(size_t size) {
    const View taken = slice(data_, at_, size);
    at_ += size;
    return taken;
  }

private:
  View data_;
  size_t at_ = 0;
};

// A place moved by a number whose low bit is its sign; a place before the start wraps past every
// size, which the read then refuses.
size_t moved(size_t place, size_t number) {
  return (number & 1U) != 0 ? place - (number >> 1U) : place + (number >> 1U);
}

} // namespace

Bytes apply(View patch, View source) {
  if (patch.size() < kMagic.size() + kFooter || read<std::array<uint8_t, 4>>(patch, 0) != kMagic) {
    throw std::runtime_error("not a BPS patch");
  }
  const size_t end = patch.size() - kFooter;
  if (crc(patch.first(patch.size() - 4)) != read<uint32_t>(patch, end + 8)) {
    throw std::runtime_error("bps: the patch is damaged");
  }
  Reader actions(patch.subspan(kMagic.size(), end - kMagic.size()));
  const size_t sourceSize = actions.number();
  const size_t targetSize = actions.number();
  if (source.size() != sourceSize || crc(source) != read<uint32_t>(patch, end)) {
    throw std::runtime_error("bps: the source is not the one the patch is for");
  }
  (void)actions.take(actions.number());
  Bytes target;
  target.reserve(targetSize);
  size_t fromSource = 0;
  size_t fromTarget = 0;
  const auto put = [&](View data) {
    target.insert(target.end(), data.begin(), data.end());
  };
  while (!actions.done()) {
    const size_t word = actions.number();
    const size_t length = (word >> 2U) + 1;
    if (length > targetSize - target.size()) {
      throw std::runtime_error("bps: the patch writes past the target's end");
    }
    switch (word & 3U) {
    case 0:
      put(slice(source, target.size(), length));
      break;
    case 1:
      put(actions.take(length));
      break;
    case 2:
      fromSource = moved(fromSource, actions.number());
      put(slice(source, fromSource, length));
      fromSource += length;
      break;
    default:
      fromTarget = moved(fromTarget, actions.number());
      // Byte by byte: it may read what it writes.
      for (size_t left = length; left != 0; --left) {
        target.push_back(read<uint8_t>(target, fromTarget++));
      }
    }
  }
  if (target.size() != targetSize || crc(target) != read<uint32_t>(patch, end + 4)) {
    throw std::runtime_error("bps: the patched file is not the one the patch makes");
  }
  return target;
}

} // namespace z3d::setup::bps
