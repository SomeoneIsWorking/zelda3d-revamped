#include "imaging/room_maps.hpp"

#include "formats/ctxb.hpp"
#include "formats/pica_texture.hpp"
#include "imaging/image.hpp"

#include <algorithm>
#include <string>
#include <string_view>

namespace z3d::setup {
namespace {

// menu/map/<dungeon>/<dungeon>_i/<room>_txt.ctxb
constexpr std::string_view kMaps = "menu/map/";
constexpr std::string_view kRooms = "_i/";

// The clear texels in the colour of a visible one that touches them, the others black.
void colourClear(Image &map) {
  const Image from = map;
  for (int y = 0; y < map.size.height; ++y) {
    for (int x = 0; x < map.size.width; ++x) {
      uint8_t *const texel = map.at(x, y);
      if (texel[3] != 0) {
        continue;
      }
      std::fill_n(texel, 3, uint8_t{0});
      for (int near = 0; near < 9; ++near) {
        const int column = std::clamp(x + near % 3 - 1, 0, map.size.width - 1);
        const int row = std::clamp(y + near / 3 - 1, 0, map.size.height - 1);
        if (const uint8_t *const beside = from.at(column, row); beside[3] != 0) {
          std::copy_n(beside, 3, texel);
          break;
        }
      }
    }
  }
}

} // namespace

Files roomMaps(const ctr::Romfs &game) {
  Files made;
  for (const auto &[path, place] : game.files()) {
    if (!path.starts_with(kMaps) || path.find(kRooms) == std::string::npos) {
      continue;
    }
    Image map = ctxb::image(game.read(path)).image;
    colourClear(map);
    made.emplace(path, ctxb::single(pica::encodeRgba4(map), map.size, pica::kRgba4));
  }
  return made;
}

} // namespace z3d::setup
