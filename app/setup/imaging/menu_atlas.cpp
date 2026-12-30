#include "imaging/menu_atlas.hpp"

#include "base/file.hpp"

#include <string>

namespace z3d::setup {

MenuAtlas menuAtlas(const Kit &kit, std::string_view game, bool newHash) {
  const std::string atlas = "prebuilt/" + std::string(game) + "/menu-atlas";
  if (!kit.has(atlas + ".png")) {
    return {};
  }
  const json::Value names = kit.table(atlas + ".json");
  const std::string &name = json::string(json::at(names, newHash ? "bytes" : "decoded"));
  MenuAtlas out{
      .images = {{name, readFile(kit.path(atlas + ".png"))}}, .touch = {}, .playStation = {}};
  // An atlas that names no button has no touch image.
  if (const std::string touch = atlas + "-touch.png"; kit.has(touch)) {
    out.touch.emplace(name, readFile(kit.path(touch)));
  }
  if (const std::string other = atlas + "-playstation.png"; kit.has(other)) {
    out.playStation.emplace(name, readFile(kit.path(other)));
  }
  return out;
}

} // namespace z3d::setup
