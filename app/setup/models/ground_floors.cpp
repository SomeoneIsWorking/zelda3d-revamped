#include "models/ground_floors.hpp"

#include "models/ground_uv.hpp"
#include "models/zsi.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace z3d::setup::ground {
namespace {

using cmb::Slice;

// Two triangles across an edge continue one surface when their normals are this close; a step, a
// bridge or a kerb is not ground running on.
constexpr double kSameSurface = 15 * (std::numbers::pi / 180);
// Positions closer than this, in world units, are one vertex.
constexpr double kSamePoint = 0.05;
// As kOnEdge, in height.
constexpr double kOnEdgeHeight = 4.0;
// Shorter shared runs than this are corners touching, not an edge.
constexpr double kShortestRun = 1.0;
constexpr double kCell = 64.0;

using Key = std::array<int64_t, 3>;
Key keyOf(const Vec3 &point) {
  Key out{};
  for (size_t i = 0; i < 3; ++i) {
    out[i] = static_cast<int64_t>(roundEven(point[i] / kSamePoint));
  }
  return out;
}

template <size_t N>
std::array<double, N> toward(const std::array<double, N> &a, const std::array<double, N> &b,
                             double t) {
  std::array<double, N> out;
  for (size_t i = 0; i < N; ++i) {
    out[i] = a[i] + t * (b[i] - a[i]);
  }
  return out;
}

} // namespace

double turning(const Vec3 &a, const Vec3 &b, const Vec3 &c) {
  return (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2]);
}

std::optional<cmb::Triangle> Floor::under(double x, double z) const {
  constexpr double kSlack = 1e-6;
  for (const cmb::Triangle &corners : triangles) {
    const Vec3 a = positions.vec3(corners[0]);
    const Vec3 b = positions.vec3(corners[1]);
    const Vec3 c = positions.vec3(corners[2]);
    const double dx1 = b[0] - a[0];
    const double dz1 = b[2] - a[2];
    const double dx2 = c[0] - a[0];
    const double dz2 = c[2] - a[2];
    const double det = dx1 * dz2 - dx2 * dz1;
    const double b1 = ((x - a[0]) * dz2 - dx2 * (z - a[2])) / det;
    const double b2 = (dx1 * (z - a[2]) - (x - a[0]) * dz1) / det;
    if (std::fabs(det) >= 1e-9 && b1 >= -kSlack && b2 >= -kSlack && b1 + b2 <= 1 + kSlack) {
      return corners;
    }
  }
  return std::nullopt;
}

bool Floor::flat(const cmb::Triangle &corners) const {
  return std::fabs(turning(positions.vec3(corners[0]), positions.vec3(corners[1]),
                           positions.vec3(corners[2]))) < 1e-6;
}

Vec3 Floor::up(const cmb::Triangle &corners) const {
  const Vec3 a = positions.vec3(corners[0]);
  const Vec3 n = cross(sub(positions.vec3(corners[1]), a), sub(positions.vec3(corners[2]), a));
  const double length = hypot({n[0], n[1], n[2]}) * (n[1] >= 0 ? 1 : -1);
  return {n[0] / length, n[1] / length, n[2] / length};
}

std::vector<Floor> floorsOf(const std::string &room, const Bytes &data) {
  std::vector<Floor> out;
  const zsi::Room parsedRoom = zsi::Room::parse(data);
  for (const size_t at : parsedRoom.models()) {
    const auto model = std::make_shared<const cmb::Model>(cmb::Model::parse(parsedRoom.from(at)));
    for (size_t number = 0; number < model->meshes.size(); ++number) {
      const cmb::Mesh &mesh = model->meshes[number];
      const int slot = model->textureOf(mesh);
      const cmb::Shape &shape = model->shapes.at(mesh.shape);
      const cmb::Slices arrays = model->arrays(shape);
      if (slot < 0 || !cmb::includes(arrays, {Slice::Position, Slice::Tex0}) ||
          model->materialEntry(mesh.material)[cmb::kMaterialBlend] != 0) {
        continue;
      }
      cmb::Column positions = *model->vertices(shape, Slice::Position);
      std::vector<cmb::Triangle> triangles = model->triangles(shape);
      if (!floor(positions, triangles)) {
        continue;
      }
      const Texture &texture = model->textures.at(static_cast<size_t>(slot));
      cmb::Column coordinates = *model->vertices(shape, Slice::Tex0);
      const auto units = unitsPerTexel(positions, coordinates, triangles, texture);
      const View name(reinterpret_cast<const uint8_t *>(texture.name.data()), texture.name.size());
      const View pixels = model->textureData(texture).value_or(View());
      const View bytes = pixels.empty() ? name : pixels;
      double area = 0.0;
      for (const auto &[a, b, c] : triangles) {
        area += std::fabs(turning(positions.vec3(a), positions.vec3(b), positions.vec3(c))) / 2;
      }
      const bool ground =
          units &&
          arrays == cmb::Slices{Slice::Position, Slice::Normal, Slice::Color, Slice::Tex0} &&
          model->wrap(mesh.material, 0) == std::pair(cmb::kRepeat, cmb::kRepeat) &&
          repeats(*model, texture);
      out.push_back({room, at, number, model, std::move(positions),
                     model->perVertex(shape, Slice::Normal), model->perVertex(shape, Slice::Color),
                     std::move(coordinates), std::move(triangles),
                     Bytes(bytes.begin(), bytes.end()), texture.name, units, ground, area});
    }
  }
  return out;
}

Border::Border(const Floor &floor) : floor_(&floor) {
  // An edge only one of the floor's triangles has.
  struct Found {
    Edge edge{};
    int count = 0;
    bool point = false;
  };
  std::map<std::pair<Key, Key>, size_t> known;
  std::vector<Found> found;
  for (const cmb::Triangle &corners : floor.triangles) {
    for (size_t side = 0; side < 3; ++side) {
      const Edge edge{corners[side], corners[(side + 1) % 3], corners[(side + 2) % 3]};
      const Key a = keyOf(floor.positions.vec3(edge[0]));
      const Key b = keyOf(floor.positions.vec3(edge[1]));
      const auto [place, first] = known.try_emplace(std::minmax(a, b), found.size());
      if (first) {
        found.push_back({edge, 0, a == b});
      }
      ++found[place->second].count;
    }
  }
  for (const Found &each : found) {
    if (each.count == 1 && !each.point) {
      edges_.push_back(each.edge);
      for (const Cell &cell : cellsOf(each.edge)) {
        grid_[cell].push_back(each.edge);
      }
    }
  }
}

std::vector<Border::Cell> Border::cellsOf(const Edge &edge) const {
  const Vec3 a = floor_->positions.vec3(edge[0]);
  const Vec3 b = floor_->positions.vec3(edge[1]);
  const auto cell = [](double at) {
    return static_cast<int>(std::floor(at / kCell));
  };
  std::vector<Cell> out;
  for (int x = cell(std::min(a[0], b[0])); x <= cell(std::max(a[0], b[0])); ++x) {
    for (int z = cell(std::min(a[2], b[2])); z <= cell(std::max(a[2], b[2])); ++z) {
      out.push_back({x, z});
    }
  }
  return out;
}

void Border::runsOn(const Border &other, std::vector<Run> &out) const {
  for (const Edge &edge : edges_) {
    std::set<std::pair<uint32_t, uint32_t>> seen;
    for (const Cell &cell : cellsOf(edge)) {
      const auto near = other.grid_.find(cell);
      if (near == other.grid_.end()) {
        continue;
      }
      for (const Edge &beyond : near->second) {
        if (seen.insert({beyond[0], beyond[1]}).second) {
          if (auto found = run(edge, *other.floor_, beyond)) {
            out.push_back(*found);
          }
        }
      }
    }
  }
}

std::optional<Run> Border::run(const Edge &edge, const Floor &other, const Edge &beyond) const {
  const Floor &ground = *floor_;
  const Vec3 a = ground.positions.vec3(edge[0]);
  const Vec3 b = ground.positions.vec3(edge[1]);
  const double dx = b[0] - a[0];
  const double dz = b[2] - a[2];
  const double length = hypot({dx, dz});
  if (length < kShortestRun) {
    return std::nullopt;
  }
  Vec2 ends{};
  for (size_t i = 0; i < 2; ++i) {
    const Vec3 point = other.positions.vec3(beyond[i]);
    const double t = ((point[0] - a[0]) * dx + (point[2] - a[2]) * dz) / (length * length);
    const double off = std::fabs((point[0] - a[0]) * dz - (point[2] - a[2]) * dx) / length;
    const double height = std::fabs(a[1] + t * (b[1] - a[1]) - point[1]);
    if (off > kOnEdge || height > kOnEdgeHeight) {
      return std::nullopt;
    }
    ends[i] = t;
  }
  const double t0 = std::max(0.0, std::min(ends[0], ends[1]));
  const double t1 = std::min(1.0, std::max(ends[0], ends[1]));
  if ((t1 - t0) * length < kShortestRun || ground.flat(edge) || other.flat(beyond) ||
      dot(ground.up(edge), other.up(beyond)) < std::cos(kSameSurface)) {
    return std::nullopt;
  }
  const auto from = ground.colours.at<4>(edge[0]);
  const auto to = ground.colours.at<4>(edge[1]);
  return Run{toward(a, b, t0),
             toward(a, b, t1),
             {toward(from, to, t0), toward(from, to, t1)},
             edge,
             &other,
             beyond};
}

} // namespace z3d::setup::ground
