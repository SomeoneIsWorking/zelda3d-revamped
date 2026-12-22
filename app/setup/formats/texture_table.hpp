// The "tex " table that CMB models and CTXB bundles share.
#pragma once

#include "base/bytes.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace z3d::setup {

struct Texture {
  std::string name;
  int width = 0;
  int height = 0;
  // Its GL format (pica_texture.hpp).
  uint32_t format = 0;
  // Its levels' bytes in the file's texture data.
  uint32_t offset = 0;
  uint32_t size = 0;
};

// The bytes of one texture's entry in the table, and where the first starts from the table's start.
inline constexpr size_t kTextureEntry = 0x24;
inline constexpr size_t kTextureEntries = 0x0C;

// The table that starts at `at`.
[[nodiscard]] std::vector<Texture> textureTable(View data, size_t at);

} // namespace z3d::setup
