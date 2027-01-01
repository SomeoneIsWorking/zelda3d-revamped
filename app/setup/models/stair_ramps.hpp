// The ramps the games draw their stairs as, before stepping.
#pragma once

#include "models/cmb.hpp"
#include "models/polygons.hpp"
#include "models/stair_paint.hpp"

#include <array>
#include <numbers>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup::stairs {

// Faces flatter than this are landings, steeper ones are walls or modelled risers; both keep their
// shape.
inline constexpr double kLeastSlope = 10 * (std::numbers::pi / 180);
inline constexpr double kMostSlope = 60 * (std::numbers::pi / 180);

using Corners = std::array<Vec3, 3>;

// The change of position per unit of v up a triangle's v gradient; none for a landing or a
// degenerate face.
[[nodiscard]] std::optional<Vec3> along(const Corners &corners, const Vec3 &v);
// The same for a triangle whose painted steps are stairs to walk up, else none.
[[nodiscard]] std::optional<Vec3> climb(const Corners &corners, const Vec3 &v,
                                        const Profile &steps);
// Whether a drawn triangle is seen from above: the underside of a porch wears steps' paint too.
[[nodiscard]] bool facesUp(const Corners &corners);

// The shapes drawn with a texture in their first slot.
[[nodiscard]] std::set<size_t> shapesWearing(const cmb::Model &model, size_t texture);
// Every shape whose texture's name `named` finds, with the texture, in the meshes' order.
[[nodiscard]] std::vector<std::pair<size_t, size_t>> stairShapes(const cmb::Model &model,
                                                                 const std::regex &named);

// Texture coordinates with each flight's v scaled about its top corner, so that a painted step
// rises `rise` units: the steps are cut, folded and painted at that size, and the top, where a
// flight meets its landing, stays where it was.
[[nodiscard]] std::vector<Vec2> resized(const std::vector<Vec3> &positions, std::vector<Vec2> uvs,
                                        const std::vector<cmb::Triangle> &triangles,
                                        const Profile &steps, double rise);

struct Box {
  double lowX;
  double lowZ;
  double highX;
  double highZ;
};
[[nodiscard]] Box boxOf(const Polygon &polygon);

// One drawn ramp triangle.
struct Ramp {
  Corners positions{};
  std::array<Vec2, 3> uvs{};
  Profile profile;
  // The model and shape it is drawn in: a flight never spans two shapes.
  std::pair<std::string, size_t> shape;
  // The convex piece of the ramp this triangle's plane and texture frame hold for, seen from above:
  // the triangle itself, or it joined with its neighbours.
  Polygon outline;

  // Whether `other` lies in this triangle's plane with the same steps painted on it.
  [[nodiscard]] bool continues(const Ramp &other) const;
  // Each corner's share of the point (x, z); none for a ramp without area seen from above.
  [[nodiscard]] std::optional<Vec3> weights(double x, double z) const;
  // The ramp plane's height over (x, z), and its texture coordinates continued there.
  [[nodiscard]] double height(double x, double z) const;
  [[nodiscard]] Vec2 uv(double x, double z) const;
  // The height of one of its steps.
  [[nodiscard]] double rise() const;

  struct Cut {
    // The part over the outline, seen from above; none when there is none.
    std::optional<Polygon> over;
    std::vector<Polygon> beside;
  };
  [[nodiscard]] Cut cut(const Polygon &polygon) const;
  // The ramp moved by `by`.
  [[nodiscard]] Ramp moved(const Vec3 &by) const;
};

// A stair shape's ramp triangles, each with its corners' indices, its painted steps `rise` high.
[[nodiscard]] std::vector<std::pair<cmb::Triangle, Ramp>>
shapeRamps(const cmb::Model &model, size_t shape, const Profile &steps, double rise);

} // namespace z3d::setup::stairs
