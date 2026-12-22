// The leaves along the plants' stems, a step of stem and its leaf an instance.
#pragma once

#include "base/python_random.hpp"
#include "vegetation/instances.hpp"

#include <span>
#include <vector>

namespace z3d::setup::vegetation {

// World units from one point of a stem to the next.
constexpr double kStemStep = 2.5;

struct Range {
  double low;
  double high;
};

[[nodiscard]] double drawn(PythonRandom &pick, Range range);
// -1 or 1.
[[nodiscard]] double eitherSide(PythonRandom &pick);

// How a stem hanging from the moss looks.
struct HungLook {
  // World units.
  Range leafLength;
  // Of its leaves, yellower (0) to bluer (1).
  Range hue;
};

// An ivy leaf's length in world units.
constexpr Range kIvyLeaf{4.0, 7.5};

// Stems lying on a wall, a leaf every other step, alternately, drooping and turned out of the wall.
[[nodiscard]] std::vector<Instance> leavedIvy(std::span<const Stem> stems, PythonRandom &pick);
// A stem hanging free, a leaf every step.
void appendLeavedHanging(std::vector<Instance> &out, const Stem &stem, const HungLook &look,
                         PythonRandom &pick);

} // namespace z3d::setup::vegetation
