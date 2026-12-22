#include "formats/gar.hpp"

#include "formats/c_string.hpp"

namespace z3d::setup::gar {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'G', 'A', 'R', 2};
constexpr size_t kCount = 0x0A;
constexpr size_t kEntries = 0x10;
constexpr size_t kOffsets = 0x14;
constexpr size_t kEntry = 12;

} // namespace

Files files(View data) {
  if (read<std::array<uint8_t, 4>>(data, 0) != kMagic) {
    throw std::runtime_error("not a GAR v2 archive");
  }
  const auto count = read<uint16_t>(data, kCount);
  const size_t entries = read<uint32_t>(data, kEntries);
  const size_t offsets = read<uint32_t>(data, kOffsets);
  Files out;
  for (size_t index = 0; index < count; ++index) {
    const size_t entry = entries + index * kEntry;
    const View file =
        slice(data, read<uint32_t>(data, offsets + index * 4), read<uint32_t>(data, entry));
    out.insert_or_assign(cString(data, read<uint32_t>(data, entry + 8)),
                         Bytes(file.begin(), file.end()));
  }
  return out;
}

} // namespace z3d::setup::gar
