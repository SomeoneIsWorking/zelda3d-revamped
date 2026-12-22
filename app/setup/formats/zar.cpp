#include "formats/zar.hpp"

#include "formats/c_string.hpp"

#include <algorithm>

namespace z3d::setup::zar {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'Z', 'A', 'R', 1};
constexpr size_t kSize = 4;
constexpr size_t kCount = 0x0A;
// Each file's size and name, and each file's start.
constexpr size_t kEntries = 0x10;
constexpr size_t kOffsets = 0x14;
constexpr size_t kEntry = 8;

struct Archive {
  size_t count;
  size_t entries;
  size_t offsets;

  explicit Archive(View data)
      : count(setup::read<uint16_t>(data, kCount)), entries(setup::read<uint32_t>(data, kEntries)),
        offsets(setup::read<uint32_t>(data, kOffsets)) {
    if (setup::read<std::array<uint8_t, 4>>(data, 0) != kMagic) {
      throw std::runtime_error("not a ZAR archive");
    }
  }
  [[nodiscard]] size_t find(View data, std::string_view name) const {
    for (size_t index = 0; index < count; ++index) {
      if (cString(data, setup::read<uint32_t>(data, entries + index * kEntry + 4)) == name) {
        return index;
      }
    }
    throw std::runtime_error("the archive has no " + std::string(name));
  }
  [[nodiscard]] size_t start(View data, size_t index) const {
    return setup::read<uint32_t>(data, offsets + index * 4);
  }
  [[nodiscard]] size_t size(View data, size_t index) const {
    return setup::read<uint32_t>(data, entries + index * kEntry);
  }
};

size_t aligned(size_t value) {
  return (value + 3) / 4 * 4;
}

} // namespace

Bytes read(View data, std::string_view name) {
  const Archive archive(data);
  const size_t index = archive.find(data, name);
  const View file = slice(data, archive.start(data, index), archive.size(data, index));
  return {file.begin(), file.end()};
}

Bytes replaced(View data, std::string_view name, View contents) {
  const Archive archive(data);
  const size_t index = archive.find(data, name);
  const size_t start = archive.start(data, index);
  const size_t end = aligned(start + archive.size(data, index));
  const View before = slice(data, 0, start);
  const View after = data.subspan(std::min(end, data.size()));
  Bytes out(before.begin(), before.end());
  out.insert(out.end(), contents.begin(), contents.end());
  out.resize(start + aligned(contents.size()));
  const size_t moved = out.size();
  out.insert(out.end(), after.begin(), after.end());
  write(out, kSize, static_cast<uint32_t>(out.size()));
  write(out, archive.entries + index * kEntry, static_cast<uint32_t>(contents.size()));
  for (size_t other = 0; other < archive.count; ++other) {
    const size_t at = archive.start(data, other);
    if (at > start) {
      write(out, archive.offsets + other * 4, static_cast<uint32_t>(at + moved - end));
    }
  }
  return out;
}

} // namespace z3d::setup::zar
