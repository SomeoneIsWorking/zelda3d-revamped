// The steps of a scene's plants, and the table the core reads them from.
#pragma once

#include "base/bytes.hpp"
#include "base/vectors.hpp"

#include <optional>
#include <span>
#include <vector>

namespace z3d::setup::vegetation {

// A stem step from `origin`, `length` along `axis` and `stemWidth` wide, lying on a wall facing
// `normal`, and the leaf on its stalk at the step's end: `leafLength` long toward `tip` (0 for
// none), `leafWidth` of its length across, its blade facing `facing`.
struct Instance {
  Vec3 origin{};
  double length = 0.0;
  Vec3 axis{};
  double stemWidth = 0.0;
  Vec3 normal{};
  double leafLength = 0.0;
  Vec3 tip{};
  double leafWidth = 0.0;
  Vec3 facing{};
  // The leaf flutters this much, from its `phase` on.
  double flutter = 0.0;
  // The card's colour where the step stands, which multiplies the marker's.
  Vec3 tint{};
  double phase = 0.0;
  // How freely the step swings at its start and its end: 0 on the wall, to 1.
  Vec2 hang{};
  // The leaf's brightness on the tint, and its turn from yellower (0) to bluer (1).
  double light = 0.0;
  double hue = 0.0;
};

// A stem's point: where it is, the wall's way out and the card's colour there, and how freely it
// swings.
struct StemPoint {
  Vec3 point{};
  Vec3 normal{};
  Vec3 color{};
  double hang = 0.0;
};
using Stem = std::vector<StemPoint>;

// `v` in the plane across `normal`, one long; nothing when it runs along the normal.
[[nodiscard]] std::optional<Vec3> tangent(const Vec3 &v, const Vec3 &normal);

// A scene's table, by the cells of a grid on x and z: u32 count, u16 columns, u16 rows, f32 x and z
// of the grid's corner, f32 cell side; a u32 a cell, rows of columns, its first instance, and one
// past the last; then the instances sorted by cell (VideoCore::IvyInstance).
[[nodiscard]] Bytes instanceTable(std::span<const Instance> instances);

} // namespace z3d::setup::vegetation
