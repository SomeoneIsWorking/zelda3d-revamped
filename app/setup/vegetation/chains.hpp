// OoT3D's drawbridge chain, an iron eye and two crossed cards of painted links, made of links of
// its own: each painted link one of iron in its place, every other one a quarter turn on. The
// model's materials, texture and shapes stay, so the game and a texture pack draw and move it as
// before.
#pragma once

#include "base/bytes.hpp"

#include <string_view>

namespace z3d::setup::vegetation {

// An actor's archive with its chain `model` linked.
[[nodiscard]] Bytes linkedChain(const Bytes &archive, std::string_view model);

} // namespace z3d::setup::vegetation
