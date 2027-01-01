#include "formats/gar.hpp"

#include "formats/c_string.hpp"

namespace z3d::setup::gar {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'G', 'A', 'R', 2};
constexpr size_t kCount = 0x0A;
constexpr size_t kEntries = 0x10;
constexpr size_t kOffsets = 0x14;
constexpr size_t kEntry = 12;

std::map<std::string, Place> places(View data) {
  if (read<std::array<uint8_t, 4>>(data, 0) != kMagic) {
    throw std::runtime_error("not a GAR v2 archive");
  }
  const auto count = read<uint16_t>(data, kCount);
  const size_t entries = read<uint32_t>(data, kEntries);
  const size_t offsets = read<uint32_t>(data, kOffsets);
  std::map<std::string, Place> out;
  for (size_t index = 0; index < count; ++index) {
    const size_t entry = entries + index * kEntry;
    out.insert_or_assign(cString(data, read<uint32_t>(data, entry + 8)),
                         Place{.offset = read<uint32_t>(data, offsets + index * 4),
                               .size = read<uint32_t>(data, entry)});
  }
  return out;
}

} // namespace

Files files(View data) {
  Files out;
  for (const auto &[name, place] : places(data)) {
    const View file = slice(data, place.offset, place.size);
    out.emplace(name, Bytes(file.begin(), file.end()));
  }
  return out;
}

Place placeOf(View data, std::string_view name) {
  const auto all = places(data);
  const auto found = all.find(std::string(name));
  if (found == all.end()) {
    throw std::runtime_error("the archive has no " + std::string(name));
  }
  return found->second;
}

} // namespace z3d::setup::gar
