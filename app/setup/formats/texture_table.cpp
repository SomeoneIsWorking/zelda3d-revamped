#include "formats/texture_table.hpp"

#include <algorithm>

namespace z3d::setup {

std::vector<Texture> textureTable(View data, size_t at) {
  const auto count = read<uint32_t>(data, at + 8);
  std::vector<Texture> textures;
  for (size_t index = 0; index < count; ++index) {
    const View entry = slice(data, at + kTextureEntries + index * kTextureEntry, kTextureEntry);
    const View name = entry.subspan(0x14, 0x10);
    textures.push_back({
        .name = {name.begin(), std::find(name.begin(), name.end(), uint8_t{0})},
        .width = read<uint16_t>(entry, 8),
        .height = read<uint16_t>(entry, 10),
        .format = read<uint32_t>(entry, 12),
        .offset = read<uint32_t>(entry, 16),
        .size = read<uint32_t>(entry, 0),
    });
  }
  return textures;
}

} // namespace z3d::setup
