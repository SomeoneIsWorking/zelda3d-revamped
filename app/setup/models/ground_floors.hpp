// A scene's floor meshes and the runs where one's border lies on another's (ground_blend).
#pragma once

#include "models/cmb.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace z3d::setup::ground {

// An edge or run lies on another when it is this close to it, seen from above: rooms built apart
// meet a little off, and one floor's edge may span several of the other's.
inline constexpr double kOnEdge = 1.0;

struct Floor {
  std::string room;
  // File offset of its model in the room, and its mesh there.
  size_t model = 0;
  size_t mesh = 0;
  std::shared_ptr<const cmb::Model> parsed;
  cmb::Column positions;
  cmb::Column normals;
  cmb::Column colours;
  cmb::Column coordinates;
  std::vector<cmb::Triangle> triangles;
  // Its bytes, or its name where the model keeps it outside.
  Bytes texture;
  std::string textureName;
  std::optional<double> unitsPerTexel;
  // Ground that repeats and may be continued onto its neighbours.
  bool ground = false;
  // Seen from above.
  double area = 0.0;

  // The first triangle under a point (x, z).
  [[nodiscard]] std::optional<cmb::Triangle> under(double x, double z) const;
  // Whether a triangle has no area seen from above.
  [[nodiscard]] bool flat(const cmb::Triangle &corners) const;
  // A triangle's unit normal, turned to face up.
  [[nodiscard]] Vec3 up(const cmb::Triangle &corners) const;
};

[[nodiscard]] std::vector<Floor> floorsOf(const std::string &room, const Bytes &data);

// Twice a triangle's area seen from above, signed by the way it turns.
[[nodiscard]] double turning(const Vec3 &a, const Vec3 &b, const Vec3 &c);

// A run of the ground's border lying on another floor's border.
struct Run {
  Vec3 start{};
  Vec3 end{};
  std::array<std::array<double, 4>, 2> colours{};
  // The ground's triangle at the run: its texture mapping continues over the other floor.
  cmb::Triangle inside{};
  const Floor *other = nullptr;
  // The other floor's triangle at the run.
  cmb::Triangle beyond{};
};

// A floor's border edges, found by the cells of a grid that they cross.
class Border {
public:
  explicit Border(const Floor &floor);
  // The runs where this ground's border lies on another floor's.
  void runsOn(const Border &other, std::vector<Run> &out) const;

private:
  // Start, end and the triangle's third corner.
  using Edge = cmb::Triangle;
  using Cell = std::array<int, 2>;
  [[nodiscard]] std::vector<Cell> cellsOf(const Edge &edge) const;
  [[nodiscard]] std::optional<Run> run(const Edge &edge, const Floor &other,
                                       const Edge &beyond) const;

  const Floor *floor_;
  std::vector<Edge> edges_;
  std::map<Cell, std::vector<Edge>> grid_;
};

} // namespace z3d::setup::ground
