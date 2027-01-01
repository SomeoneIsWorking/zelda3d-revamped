#include "models/stair_ramps.hpp"

#include "base/present.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string_view>

namespace z3d::setup::stairs {
namespace {

using cmb::Slice;

// Painted steps rise between these (N64 units). Link walks up a 16 unit step (z2_kindan2) and
// stops at a 25 unit one; lower than the first, the texture's rows run up the slope, not across.
constexpr double kLeastRise = 3.0;
constexpr double kMostRise = 20.0;
// A collision edge this close to a ramp's edge is that edge: no sliver is cut off between them.
constexpr double kSameEdge = 1.0;

} // namespace

std::optional<Vec3> along(const Corners &corners, const Vec3 &v) {
  const Vec3 e1 = sub(corners[1], corners[0]);
  const Vec3 e2 = sub(corners[2], corners[0]);
  const double up = std::fabs(unit(cross(e1, e2))[1]);
  if (up < std::cos(kMostSlope) || up > std::cos(kLeastSlope)) {
    return std::nullopt;
  }
  const double d1 = v[1] - v[0];
  const double d2 = v[2] - v[0];
  const double a11 = dot(e1, e1);
  const double a12 = dot(e1, e2);
  const double a22 = dot(e2, e2);
  const double det = a11 * a22 - a12 * a12;
  if (std::fabs(det) < kEpsilon) {
    return std::nullopt;
  }
  const double a = (d1 * a22 - d2 * a12) / det;
  const double b = (d2 * a11 - d1 * a12) / det;
  const Vec3 g{a * e1[0] + b * e2[0], a * e1[1] + b * e2[1], a * e1[2] + b * e2[2]};
  const double g2 = dot(g, g);
  if (g2 < kEpsilon) {
    return std::nullopt;
  }
  return Vec3{g[0] / g2, g[1] / g2, g[2] / g2};
}

std::optional<Vec3> climb(const Corners &corners, const Vec3 &v, const Profile &steps) {
  const auto d = along(corners, v);
  if (!d) {
    return std::nullopt;
  }
  const double rise = std::fabs((*d)[1]) / steps.stepsPerTile;
  return rise >= kLeastRise && rise <= kMostRise ? d : std::nullopt;
}

bool facesUp(const Corners &corners) {
  return cross(sub(corners[1], corners[0]), sub(corners[2], corners[0]))[1] > 0;
}

std::set<size_t> shapesWearing(const cmb::Model &model, size_t texture) {
  std::set<size_t> out;
  for (const cmb::Mesh &mesh : model.meshes) {
    if (model.textureOf(mesh) == static_cast<int>(texture)) {
      out.insert(mesh.shape);
    }
  }
  return out;
}

std::vector<std::pair<size_t, size_t>> stairShapes(const cmb::Model &model,
                                                   const std::regex &named) {
  std::vector<std::pair<size_t, size_t>> out;
  for (const cmb::Mesh &mesh : model.meshes) {
    const int slot = model.textureOf(mesh);
    if (slot < 0) {
      continue;
    }
    const auto texture = static_cast<size_t>(slot);
    if (std::regex_search(model.textures.at(texture).name, named) &&
        std::ranges::find(out, size_t{mesh.shape}, &std::pair<size_t, size_t>::first) ==
            out.end()) {
      out.emplace_back(mesh.shape, texture);
    }
  }
  return out;
}

std::vector<Vec2> resized(const std::vector<Vec3> &positions, std::vector<Vec2> uvs,
                          const std::vector<cmb::Triangle> &triangles, const Profile &steps,
                          double rise) {
  std::map<Key, size_t> corners;
  Groups groups;
  const auto cornerOf = [&](uint32_t index) {
    const auto [place, first] = corners.try_emplace(keyOf(positions.at(index)), corners.size());
    return first ? groups.add() : place->second;
  };
  std::vector<std::pair<cmb::Triangle, double>> climbs;
  for (const cmb::Triangle &triangle : triangles) {
    const auto [a, b, c] = triangle;
    const Corners at{positions.at(a), positions.at(b), positions.at(c)};
    const auto d = climb(at, {uvs.at(a)[1], uvs.at(b)[1], uvs.at(c)[1]}, steps);
    if (!d || !facesUp(at)) {
      continue;
    }
    climbs.emplace_back(triangle, std::fabs((*d)[1]) / steps.stepsPerTile);
    for (const uint32_t index : triangle) {
      groups.join(cornerOf(index), cornerOf(a));
    }
  }
  struct Flight {
    Sum painted;
    double count = 0.0;
    double topY = -std::numeric_limits<double>::infinity();
    double topV = 0.0;
  };
  std::vector<Flight> flights(corners.size());
  for (const auto &[triangle, painted] : climbs) {
    Flight &flight = flights[groups.of(cornerOf(triangle[0]))];
    flight.painted.add(painted);
    flight.count += 1;
    for (const uint32_t index : triangle) {
      if (positions[index][1] > flight.topY) {
        flight.topY = positions[index][1];
        flight.topV = uvs[index][1];
      }
    }
  }
  for (size_t i = 0; i < std::min(uvs.size(), positions.size()); ++i) {
    if (const auto corner = corners.find(keyOf(positions[i])); corner != corners.end()) {
      const Flight &flight = flights[groups.of(corner->second)];
      const double scale = flight.painted.value() / flight.count / rise;
      uvs[i][1] = flight.topV + (uvs[i][1] - flight.topV) * scale;
    }
  }
  return uvs;
}

Box boxOf(const Polygon &polygon) {
  Box out{polygon.at(0)[0], polygon[0][2], polygon[0][0], polygon[0][2]};
  for (const Vec3 &corner : polygon) {
    out = {std::min(out.lowX, corner[0]), std::min(out.lowZ, corner[2]),
           std::max(out.highX, corner[0]), std::max(out.highZ, corner[2])};
  }
  return out;
}

bool Ramp::continues(const Ramp &other) const {
  if (other.profile != profile) {
    return false;
  }
  for (size_t i = 0; i < 3; ++i) {
    const auto [x, y, z] = other.positions[i];
    const Vec2 mine = uv(x, z);
    if (std::fabs(height(x, z) - y) > kKey ||
        std::fabs(std::remainder(mine[0] - other.uvs[i][0], 1.0)) > kKey ||
        std::fabs(std::remainder(mine[1] - other.uvs[i][1], 1.0)) > kKey) {
      return false;
    }
  }
  return true;
}

std::optional<Vec3> Ramp::weights(double x, double z) const {
  const auto &[a, b, c] = positions;
  const double det = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
  if (std::fabs(det) < kEpsilon) {
    return std::nullopt;
  }
  const double wa = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / det;
  const double wb = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / det;
  return Vec3{wa, wb, 1 - wa - wb};
}

// What a ramp lacks where it stands upright.
constexpr std::string_view kShares = "place on a ramp seen from above";

double Ramp::height(double x, double z) const {
  return dot(present(weights(x, z), kShares), {positions[0][1], positions[1][1], positions[2][1]});
}

Vec2 Ramp::uv(double x, double z) const {
  const Vec3 w = present(weights(x, z), kShares);
  return {dot(w, {uvs[0][0], uvs[1][0], uvs[2][0]}), dot(w, {uvs[0][1], uvs[1][1], uvs[2][1]})};
}

double Ramp::rise() const {
  const auto d = along(positions, {uvs[0][1], uvs[1][1], uvs[2][1]});
  return d ? std::fabs((*d)[1]) / profile.stepsPerTile : 0.0;
}

Ramp::Cut Ramp::cut(const Polygon &polygon) const {
  const double sign = turn(outline) > 0 ? 1 : -1;
  Cut out{polygon, {}};
  for (size_t i = 0; i < outline.size(); ++i) {
    const Vec3 &a = outline[i];
    const Vec3 &b = outline[(i + 1) % outline.size()];
    const double length = hypot({b[0] - a[0], b[2] - a[2]}) * sign;
    if (std::fabs(length) < kEpsilon) {
      return {std::nullopt, {polygon}};
    }
    // How far inside the edge each corner is; past it, below zero.
    std::vector<double> inward;
    for (const Vec3 &at : *out.over) {
      inward.push_back(((b[0] - a[0]) * (at[2] - a[2]) - (b[2] - a[2]) * (at[0] - a[0])) / length);
    }
    if (std::ranges::max(inward) <= kSameEdge) {
      return {std::nullopt, {polygon}};
    }
    if (std::ranges::min(inward) >= -kSameEdge) {
      continue;
    }
    auto [beside, over] = halves(*out.over, inward);
    out.beside.push_back(std::move(beside));
    out.over = std::move(over);
  }
  return out;
}

Ramp Ramp::moved(const Vec3 &by) const {
  Ramp out = *this;
  for (Vec3 &at : out.positions) {
    at = add(at, by);
  }
  for (Vec3 &at : out.outline) {
    at = add(at, by);
  }
  return out;
}

std::vector<std::pair<cmb::Triangle, Ramp>> shapeRamps(const cmb::Model &model, size_t shape,
                                                       const Profile &steps, double rise) {
  const cmb::Shape &drawn = model.shapes.at(shape);
  const cmb::Column stored = model.column(drawn, Slice::Position);
  const cmb::Column coordinates = model.column(drawn, Slice::Tex0);
  std::vector<Vec3> positions;
  positions.reserve(stored.size());
  for (size_t i = 0; i < stored.size(); ++i) {
    positions.push_back(stored.vec3(i));
  }
  std::vector<Vec2> uvs;
  uvs.reserve(coordinates.size());
  for (size_t i = 0; i < coordinates.size(); ++i) {
    uvs.push_back(coordinates.vec2(i));
  }
  const std::vector<cmb::Triangle> triangles = model.triangles(drawn);
  uvs = resized(positions, std::move(uvs), triangles, steps, rise);
  std::vector<std::pair<cmb::Triangle, Ramp>> out;
  for (const cmb::Triangle &triangle : triangles) {
    const auto [a, b, c] = triangle;
    const Corners corners{positions.at(a), positions.at(b), positions.at(c)};
    const std::array<Vec2, 3> at{uvs.at(a), uvs.at(b), uvs.at(c)};
    if (facesUp(corners) && climb(corners, {at[0][1], at[1][1], at[2][1]}, steps)) {
      out.emplace_back(
          triangle,
          Ramp{corners, at, steps, {model.name, shape}, {corners.begin(), corners.end()}});
    }
  }
  return out;
}

} // namespace z3d::setup::stairs
