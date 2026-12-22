// Convex polygons seen from above, for the stairs: cut, joined and named by their corners.
#pragma once

#include "base/vectors.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace z3d::setup::stairs {

using Polygon = std::vector<Vec3>;

// Corners closer than this, in world units, are one.
inline constexpr double kKey = 1e-3;
inline constexpr double kEpsilon = 1e-9;

using Key = std::array<int64_t, 3>;
[[nodiscard]] inline int64_t keyOf(double value) {
  return static_cast<int64_t>(roundEven(value / kKey));
}
[[nodiscard]] inline Key keyOf(const Vec3 &position) {
  return {keyOf(position[0]), keyOf(position[1]), keyOf(position[2])};
}

// Python's %: the rest has the divisor's sign.
[[nodiscard]] inline double modulo(double value, double by) {
  const double rest = std::fmod(value, by);
  return rest != 0.0 && (rest < 0.0) != (by < 0.0) ? rest + by : rest;
}

template <size_t N>
[[nodiscard]] std::array<double, N> lerp(const std::array<double, N> &a,
                                         const std::array<double, N> &b, double f) {
  std::array<double, N> out;
  for (size_t i = 0; i < N; ++i) {
    out[i] = a[i] + (b[i] - a[i]) * f;
  }
  return out;
}

// Items in groups that grow together.
class Groups {
public:
  explicit Groups(size_t count = 0);
  size_t add();
  [[nodiscard]] size_t of(size_t item);
  void join(size_t item, size_t with);

private:
  std::vector<size_t> parents_;
};

// Twice a polygon's area seen from above, positive when it turns from +x toward +z.
[[nodiscard]] double turn(const Polygon &polygon);

// A convex polygon as triangles around its first corner.
template <typename Corner>
[[nodiscard]] std::vector<std::array<Corner, 3>> fan(const std::vector<Corner> &polygon) {
  std::vector<std::array<Corner, 3>> out;
  for (size_t i = 1; i + 1 < polygon.size(); ++i) {
    out.push_back({polygon[0], polygon[i], polygon[i + 1]});
  }
  return out;
}

// A convex polygon cut where `values`, one a corner, change sign: the part below zero and the part
// above.
[[nodiscard]] std::pair<Polygon, Polygon> halves(const Polygon &polygon,
                                                 const std::vector<double> &values);

struct Joined {
  Polygon outline;
  // The polygons in it.
  std::vector<size_t> members;
};
// Convex polygons joined along shared edges wherever `same` puts two of them in one surface and
// the two together are still convex seen from above. Fewer, larger pieces mean fewer cuts later.
[[nodiscard]] std::vector<Joined> joined(const std::vector<Polygon> &polygons,
                                         const std::function<bool(size_t, size_t)> &same);

} // namespace z3d::setup::stairs
