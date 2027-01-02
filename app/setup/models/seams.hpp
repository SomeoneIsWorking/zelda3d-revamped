// Clock Town's room models split along the lines where its sections meet
// (patch/mm3d/town_plan.hpp): no triangle lies across one, so the patch shows each section up to
// the line by whole triangles. The Laundry Pool gets the wall beside its mouth that no model has, and the
// plates by North's gate go on along its wall.
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string_view>

namespace z3d::setup::seams {

// The room at a romfs path, split; none for one without such a line.
[[nodiscard]] std::optional<Bytes> splitRoom(std::string_view path, const Bytes &room);

} // namespace z3d::setup::seams
