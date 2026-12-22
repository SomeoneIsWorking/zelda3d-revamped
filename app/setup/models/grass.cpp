#include "models/grass.hpp"

#include "models/cmb.hpp"
#include "models/zsi.hpp"

#include <ranges>

namespace z3d::setup::grass {
namespace {

using cmb::Slice;

// A card faces sideways: its area's share facing up stays under this.
constexpr double kUpright = 0.3;

bool upright(const cmb::Column &positions, const std::vector<cmb::Triangle> &triangles) {
  double up = 0.0;
  double total = 0.0;
  for (const auto &[a, b, c] : triangles) {
    const Vec3 corner = positions.vec3(a);
    const Vec3 normal = cross(sub(positions.vec3(b), corner), sub(positions.vec3(c), corner));
    total += hypot({normal[0], normal[1], normal[2]});
    up += std::fabs(normal[1]);
  }
  return total > 0 && up / total < kUpright;
}

} // namespace

std::pair<Bytes, std::vector<std::string>> clearedRoom(Bytes data, const std::regex &named) {
  const zsi::Room room = zsi::Room::parse(std::move(data));
  // The room's own model, alone in its entry; entries an install added (ground_blend) may follow.
  const auto [base, translucent] = room.firstEntry();
  if (!base || translucent) {
    return {room.data, {}};
  }
  const cmb::Model model = cmb::Model::parse(room.from(*base));
  std::vector<size_t> found;
  std::vector<std::string> lines;
  for (size_t number = 0; number < model.meshes.size(); ++number) {
    const cmb::Mesh &mesh = model.meshes[number];
    const int slot = model.textureOf(mesh);
    if (slot < 0) {
      continue;
    }
    const std::string &name = model.textures.at(static_cast<size_t>(slot)).name;
    const cmb::Shape &shape = model.shapes.at(mesh.shape);
    const Bytes record = model.materialEntry(mesh.material);
    if (!std::regex_search(name, named) || record[cmb::kMaterialAlphaTest] == 0 ||
        record[cmb::kMaterialBlend] != 0 ||
        !cmb::includes(model.arrays(shape),
                       {Slice::Position, Slice::Normal, Slice::Color, Slice::Tex0})) {
      continue;
    }
    if (upright(*model.vertices(shape, Slice::Position), model.triangles(shape))) {
      found.push_back(number);
      lines.push_back(name + " (mesh " + std::to_string(number) + "): dropped");
    }
  }
  if (found.empty()) {
    return {room.data, {}};
  }
  cmb::Model left = model;
  for (const size_t number : std::views::reverse(found)) {
    left = cmb::Model::parse(left.withoutMesh(number));
  }
  return {room.withModel(*base, left.data), std::move(lines)};
}

} // namespace z3d::setup::grass
