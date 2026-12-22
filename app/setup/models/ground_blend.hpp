// Ground faded across the edge where it meets another floor.
//
// A floor mesh that stops at another (Kokiri Forest's grass at the dirt road, `s04_road_01r`) meets
// it in a hard line: the two textures' art differs at the edge, and a texture pack's redraws differ
// more. Along every edge a repeating ground texture (ground_uv) shares with another floor mesh, a
// strip of the ground continues onto the other mesh at the ground's own mapping and fades out. The
// strip is one more mesh of the other floor's model, so it draws after that floor (a room's meshes
// draw after an earlier room's), blended, with the ground's material and texture copied into that
// model.
#pragma once

#include "base/bytes.hpp"

#include <string>
#include <vector>

namespace z3d::setup::ground {

struct Faded {
  // The rooms that changed.
  Files rooms;
  // A line for each strip.
  std::vector<std::string> lines;
};
// One scene's rooms, read together.
[[nodiscard]] Faded fadedScene(const Files &rooms);

} // namespace z3d::setup::ground
