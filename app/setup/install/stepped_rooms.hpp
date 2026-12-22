// The rooms with stairs, stepped: a layer of files for each size and style of step the player can
// choose.
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"
#include "models/bgcheck.hpp"
#include "models/stair_paint.hpp"
#include "models/stairs.hpp"
#include "models/stone_texture.hpp"

#include <map>
#include <memory>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup {

// A choice of the patch's stairs option.
struct StairsLayer {
  // In the set's mods folder, beside its romfs.
  std::string folder;
  std::unique_ptr<stairs::Style> style;
};
// `game`'s choices, their stone ones in `stone`, which must outlive them.
[[nodiscard]] std::vector<StairsLayer> stairsLayers(const Kit &kit, std::string_view game,
                                                    stairs::StoneTextures &stone);

// For each layer the rooms it steps and their scenes, whose collision is stepped with them. `rooms`
// and `scenes` are every one of the game's, `named` finds a stair texture's name. Throws when a
// stepped scene is over what the game has room for.
[[nodiscard]] std::vector<Files> steppedRooms(const Files &rooms, const Files &scenes,
                                              const std::regex &named, stairs::Paints &paints,
                                              const std::vector<StairsLayer> &layers,
                                              const bgcheck::Rules &rules,
                                              const std::map<std::string, int> &sceneIds);

} // namespace z3d::setup
