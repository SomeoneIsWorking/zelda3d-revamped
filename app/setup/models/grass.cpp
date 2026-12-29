#include "models/grass.hpp"

#include "models/cmb.hpp"
#include "models/zsi.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup::grass {
namespace {

using cmb::Slice;

// A card faces sideways: its area's share facing up stays under this.
constexpr double kUpright = 0.3;
// A model's name in its file, padded with zeros.
constexpr size_t kNameAt = 0x10;
using ModelName = std::array<char, 16>;
static_assert(kCardsModel.size() < std::tuple_size_v<ModelName>);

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

// The mesh as it is, with the vertices its triangles use and no others.
cmb::Part partOf(const cmb::Model &model, size_t number) {
  const cmb::Mesh &mesh = model.meshes[number];
  const cmb::Shape &shape = model.shapes.at(mesh.shape);
  cmb::Part part{number, model.materialEntry(mesh.material), {}, {}};
  std::vector<uint32_t> used;
  std::map<uint32_t, uint32_t> places;
  for (const uint32_t vertex : model.indices(shape)) {
    const auto [place, fresh] = places.emplace(vertex, static_cast<uint32_t>(used.size()));
    if (fresh) {
      used.push_back(vertex);
    }
    part.indices.push_back(place->second);
  }
  part.vertices = cmb::columnsFor(model.arrays(shape));
  for (auto &[slice, column] : part.vertices) {
    const cmb::Column whole = model.column(shape, slice);
    for (const uint32_t vertex : used) {
      column.push(whole[vertex]);
    }
  }
  return part;
}

} // namespace

Bytes withCardsApart(Bytes data, const std::regex &named) {
  const zsi::Room room = zsi::Room::parse(std::move(data));
  // The room's own model, alone in its entry; entries an install added (ground_blend) may follow.
  const auto [base, translucent] = room.firstEntry();
  if (!base || translucent) {
    return room.data;
  }
  const cmb::Model model = cmb::Model::parse(room.from(*base));
  std::vector<size_t> found;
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
    if (upright(model.column(shape, Slice::Position), model.triangles(shape))) {
      found.push_back(number);
    }
  }
  if (found.empty()) {
    return room.data;
  }
  std::vector<cmb::Part> cards;
  cards.reserve(found.size());
  for (const size_t number : found) {
    cards.push_back(partOf(model, number));
  }
  Bytes apart = model.alone(std::move(cards));
  ModelName name{};
  std::ranges::copy(kCardsModel, name.begin());
  write(apart, kNameAt, name);
  cmb::Model left = model;
  for (const size_t number : std::views::reverse(found)) {
    left = cmb::Model::parse(left.withoutMesh(number));
  }
  // Centred at 0: the game draws an entry's model moved to its centre.
  return zsi::Room::parse(room.withModel(*base, left.data))
      .withEntries({{{0.0, 0.0, 0.0}, zsi::kEverywhere, std::move(apart)}});
}

} // namespace z3d::setup::grass
