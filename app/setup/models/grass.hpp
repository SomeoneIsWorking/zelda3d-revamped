// The game's grass cards dropped from its rooms: the lawn (lawn.hpp) is the grass. The remakes
// stand grass up as flat upright cards (Kokiri Forest's `s04_kusa_03`: quads about 65 units long
// and 15 tall along the ground's edges), alpha-tested and drawn from both sides.
#pragma once

#include "base/bytes.hpp"

#include <regex>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup::grass {

// The room without its grass cards (upright alpha-tested meshes whose texture `named` names), and
// a line for each dropped.
[[nodiscard]] std::pair<Bytes, std::vector<std::string>> clearedRoom(Bytes data,
                                                                     const std::regex &named);

} // namespace z3d::setup::grass
