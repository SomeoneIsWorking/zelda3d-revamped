#include "models/ground_uv.hpp"

#include "models/cmb_layout.hpp"
#include "models/zsi.hpp"

#include <map>
#include <numbers>
#include <set>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <limits>

namespace z3d::setup::ground {
namespace {

using cmb::Slice;

// Share of a mesh's shared edges whose two sides run the texture differently that makes it a
// patchwork; a continuously mapped mesh has none.
constexpr double kPatchwork = 0.1;
// Share of a mesh's area that must face up (its normal within kFloorSlope of up) to map it from
// above.
constexpr double kFloorArea = 0.9;
constexpr double kFloorSlope = 40 * (std::numbers::pi / 180);
// How far, in texels, the two sides of a shared edge may run apart and still be one mapping.
constexpr double kSameRun = 1.5;

constexpr std::array<std::pair<size_t, size_t>, 3> kSides{{{0, 1}, {1, 2}, {2, 0}}};

// The share of shared edges whose two sides run the texture differently.
double patchwork(const cmb::Column &positions, const std::vector<cmb::Triangle> &triangles,
                 const cmb::Column &coordinates, const Texture &texture) {
  using Ends = std::pair<uint32_t, uint32_t>;
  std::map<std::pair<Vec3, Vec3>, std::vector<Ends>> sides;
  for (const cmb::Triangle &corners : triangles) {
    for (const auto &[a, b] : kSides) {
      Ends ends{corners[a], corners[b]};
      if (positions.vec3(ends.second) < positions.vec3(ends.first)) {
        std::swap(ends.first, ends.second);
      }
      sides[{positions.vec3(ends.first), positions.vec3(ends.second)}].push_back(ends);
    }
  }
  int shared = 0;
  int differ = 0;
  const auto run = [&](const Ends &ends) {
    const Vec2 from = coordinates.vec2(ends.first);
    const Vec2 to = coordinates.vec2(ends.second);
    return Vec2{(to[0] - from[0]) * texture.width, (to[1] - from[1]) * texture.height};
  };
  for (const auto &[edge, found] : sides) {
    if (found.size() != 2) {
      continue;
    }
    ++shared;
    const Vec2 one = run(found[0]);
    const Vec2 two = run(found[1]);
    if (std::fabs(one[0] - two[0]) > kSameRun || std::fabs(one[1] - two[1]) > kSameRun) {
      ++differ;
    }
  }
  return shared != 0 ? static_cast<double>(differ) / shared : 0.0;
}

// Shapes whose texture coordinates another shape reads too: their scale is not theirs alone.
std::set<size_t> sharing(const cmb::Model &model) {
  std::unordered_map<size_t, size_t> owners;
  std::set<size_t> out;
  for (size_t number = 0; number < model.shapes.size(); ++number) {
    const cmb::Shape &shape = model.shapes[number];
    if (!model.arrays(shape).contains(Slice::Tex0)) {
      continue;
    }
    const cmb::Attribute &attribute = shape.attribute(Slice::Tex0);
    const size_t stride = 2 * cmb::sizeOf(cmb::componentOf(attribute.dataType));
    for (const uint32_t index : model.indices(shape)) {
      const auto [owner, first] = owners.try_emplace(attribute.start + index * stride, number);
      if (!first && owner->second != number) {
        out.insert({owner->second, number});
      }
    }
  }
  return out;
}

// The mesh's texture coordinates by position, written in place into `room`, where its model starts
// at `base`.
void lay(Bytes &room, size_t base, const cmb::Model &model, const cmb::Shape &shape,
         const cmb::Column &positions, const std::set<uint32_t> &used, const Texture &texture,
         double units) {
  const cmb::Attribute &attribute = shape.attribute(Slice::Tex0);
  std::vector<std::pair<uint32_t, Vec2>> placed;
  double largest = 0.0;
  for (const uint32_t index : used) {
    const Vec3 at = positions.vec3(index);
    const Vec2 point{at[0] / (units * texture.width), -at[2] / (units * texture.height)};
    placed.emplace_back(index, point);
    largest = std::max({largest, std::fabs(point[0]), std::fabs(point[1])});
  }
  const size_t start =
      base + model.slices[static_cast<size_t>(Slice::Tex0)].offset + attribute.start;
  cmb::withComponent(cmb::componentOf(attribute.dataType), [&]<typename T>(T) {
    double scale = attribute.scale;
    if constexpr (!std::is_floating_point_v<T>) {
      scale = largest / static_cast<double>(std::numeric_limits<T>::max());
      write(room, base + model.attributeAt(shape, Slice::Tex0) + cmb::kAttributeScale,
            static_cast<float>(scale));
    }
    for (const auto &[index, point] : placed) {
      for (size_t axis = 0; axis < 2; ++axis) {
        const double raw = point[axis] / scale;
        write(room, start + (size_t{index} * 2 + axis) * sizeof(T),
              static_cast<T>(std::is_floating_point_v<T> ? raw : roundEven(raw)));
      }
    }
  });
}

bool holdsNegatives(uint16_t type) {
  using enum cmb::Component;
  const cmb::Component component = cmb::componentOf(type);
  return component != UnsignedByte && component != UnsignedShort && component != UnsignedInt;
}

void remap(Bytes &room, size_t base, std::vector<std::string> &mapped) {
  const cmb::Model model = cmb::Model::parse(View(room).subspan(base));
  const std::set<size_t> shared = sharing(model);
  for (const cmb::Mesh &mesh : model.meshes) {
    const int slot = model.textureOf(mesh);
    const cmb::Shape &shape = model.shapes.at(mesh.shape);
    if (slot < 0 || shared.contains(mesh.shape) ||
        !cmb::includes(model.arrays(shape), {Slice::Position, Slice::Tex0}) ||
        model.wrap(mesh.material, 0) != std::pair(cmb::kRepeat, cmb::kRepeat) ||
        !holdsNegatives(shape.attribute(Slice::Tex0).dataType)) {
      continue;
    }
    const Texture &texture = model.textures.at(static_cast<size_t>(slot));
    if (!repeats(model, texture)) {
      continue;
    }
    const cmb::Column positions = model.column(shape, Slice::Position);
    const cmb::Column coordinates = model.column(shape, Slice::Tex0);
    const std::vector<cmb::Triangle> faces = model.triangles(shape);
    if (!floor(positions, faces) ||
        patchwork(positions, faces, coordinates, texture) < kPatchwork) {
      continue;
    }
    const auto units = unitsPerTexel(positions, faces, coordinates, texture);
    if (!units) {
      continue;
    }
    std::set<uint32_t> used;
    for (const cmb::Triangle &corners : faces) {
      used.insert(corners.begin(), corners.end());
    }
    lay(room, base, model, shape, positions, used, texture, *units);
    mapped.push_back(texture.name);
  }
}

} // namespace

bool floor(const cmb::Column &positions, const std::vector<cmb::Triangle> &triangles) {
  double up = 0.0;
  double total = 0.0;
  const double steepest = std::cos(kFloorSlope);
  for (const auto &[a, b, c] : triangles) {
    const Vec3 corner = positions.vec3(a);
    const Vec3 normal = cross(sub(positions.vec3(b), corner), sub(positions.vec3(c), corner));
    const double area = hypot({normal[0], normal[1], normal[2]});
    total += area;
    if (area != 0.0 && std::fabs(normal[1]) / area >= steepest) {
      up += area;
    }
  }
  return total > 0 && up / total >= kFloorArea;
}

std::optional<double> unitsPerTexel(const cmb::Column &positions,
                                    const std::vector<cmb::Triangle> &triangles,
                                    const cmb::Column &coordinates, const Texture &texture) {
  std::vector<double> found;
  for (const cmb::Triangle &corners : triangles) {
    for (const auto &[a, b] : kSides) {
      const Vec2 from = coordinates.vec2(corners[a]);
      const Vec2 to = coordinates.vec2(corners[b]);
      const double run =
          hypot({(to[0] - from[0]) * texture.width, (to[1] - from[1]) * texture.height});
      if (run > 1) {
        const Vec3 start = positions.vec3(corners[a]);
        const Vec3 end = positions.vec3(corners[b]);
        found.push_back(hypot({start[0] - end[0], start[2] - end[2]}) / run);
      }
    }
  }
  if (found.empty()) {
    return std::nullopt;
  }
  return median(std::move(found));
}

std::pair<Bytes, std::vector<std::string>> mappedRoom(Bytes data) {
  std::vector<std::string> mapped;
  for (const size_t model : zsi::Room::parse(data).models()) {
    remap(data, model, mapped);
  }
  return {std::move(data), std::move(mapped)};
}

} // namespace z3d::setup::ground
