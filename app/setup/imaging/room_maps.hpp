// The dungeon rooms' minimaps without a line round their plates: a texture's clear texels are
// white, and filtering takes that white in at the plate's edge once the picture is larger than the
// 3DS's. Each clear texel gets the colour of the plate beside it (docs/issues/0156).
#pragma once

#include "base/bytes.hpp"
#include "formats/ctr.hpp"

namespace z3d::setup {

// Every room's map of the game anew, by its path; none for a game without such files. A texture
// pack's images of them, made for the game's own texels, are found by those and so no longer used:
// a pack has some of the rooms alone.
[[nodiscard]] Files roomMaps(const ctr::Romfs &game);

} // namespace z3d::setup
