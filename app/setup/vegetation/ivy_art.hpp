// The ivy's art: its texture, drawn here, and the marker model that wears it, which the renderer
// draws once an instance in the card's own material.
#pragma once

#include "models/cmb.hpp"

#include <cstddef>

namespace z3d::setup::vegetation {

// A leaf and a stem piece in the material of a card's `mesh`, both sides drawn.
[[nodiscard]] Bytes ivyMarker(const cmb::Model &model, size_t mesh);

// The texture pack's finer copy of the marker's texture, by its file name.
[[nodiscard]] Files ivyPackImages(bool newHash);

} // namespace z3d::setup::vegetation
