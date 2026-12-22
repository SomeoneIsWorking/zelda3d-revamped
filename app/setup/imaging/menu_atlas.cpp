#include "imaging/menu_atlas.hpp"

#include "base/file.hpp"

#include <string>

namespace z3d::setup {

Files menuAtlas(const Kit &kit, std::string_view game, bool newHash) {
  const std::string atlas = "prebuilt/" + std::string(game) + "/menu-atlas";
  if (!kit.has(atlas + ".png")) {
    return {};
  }
  const json::Value names = kit.table(atlas + ".json");
  return {{json::string(json::at(names, newHash ? "bytes" : "decoded")),
           readFile(kit.path(atlas + ".png"))}};
}

} // namespace z3d::setup
