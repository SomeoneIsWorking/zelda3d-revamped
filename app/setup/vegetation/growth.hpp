// Ivy grown over a climbable card's faces: from seeds spread over the card, stems climb, wander and
// branch, and where one runs off a top edge it hangs down from it; leaves stand along them.
#pragma once

#include "vegetation/instances.hpp"

#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace z3d::setup::vegetation {

struct Face {
  std::array<Vec3, 3> corners{};
  // Out of the wall, the side the card's normals face.
  Vec3 normal{};
  std::array<Vec3, 3> colors{};
};

[[nodiscard]] double area(const Face &face);

// The same `seed` grows the same ivy.
[[nodiscard]] std::vector<Instance> grownIvy(std::span<const Face> faces, std::string_view seed);

} // namespace z3d::setup::vegetation
