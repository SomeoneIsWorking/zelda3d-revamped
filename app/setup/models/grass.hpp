// The game's grass cards apart from its rooms' models, for the patch to draw in place of our lawn
// (lawn.hpp) and leave out with it (patch/oot3d/lawn_grass.cpp's drawRoomModel). The remakes
// stand grass up as flat upright cards (Kokiri Forest's `s04_kusa_03`: quads about 65 units long
// and 15 tall along the ground's edges), alpha-tested and drawn from both sides.
#pragma once

#include "base/bytes.hpp"

#include <regex>
#include <string_view>

namespace z3d::setup::grass {

// The name of the cards' own model, by which the patch knows it.
inline constexpr std::string_view kCardsModel = "z3d_grass_cards";

// The room with its grass cards (upright alpha-tested meshes whose texture `named` names) in an
// entry of their own, kCardsModel; as it was where it has none.
[[nodiscard]] Bytes withCardsApart(Bytes data, const std::regex &named);

} // namespace z3d::setup::grass
