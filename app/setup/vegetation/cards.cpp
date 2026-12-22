#include "vegetation/cards.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <ranges>
#include <set>
#include <stdexcept>
#include <utility>

namespace z3d::setup::vegetation {
namespace {

using Key = std::array<int64_t, 3>;
using Triangles = std::span<const cmb::Triangle>;

// Corners this near are one.
constexpr double kSamePlace = 0.05;

Key keyOf(const Vec3 &point, double side) {
  Key key{};
  for (size_t axis = 0; axis < 3; ++axis) {
    key[axis] = static_cast<int64_t>(roundEven(point[axis] / side));
  }
  return key;
}

// Of the texture, both ways; a group of faces that wears less is a sprite.
constexpr double kSpriteSpan = 0.5;

Vec3 faceOf(const Vec3 &a, const Vec3 &b, const Vec3 &c) {
  return cross(sub(b, a), sub(c, a));
}

// The normals of a card that has none: each corner's faces', by their winding, summed by point.
cmb::Column smoothNormals(const cmb::Column &positions, Triangles triangles) {
  std::map<Key, Vec3> summed;
  for (const auto &[a, b, c] : triangles) {
    const Vec3 face = faceOf(positions.vec3(a), positions.vec3(b), positions.vec3(c));
    for (const uint32_t corner : {a, b, c}) {
      Vec3 &total = summed[keyOf(positions.vec3(corner), kSamePlace)];
      total = add(total, face);
    }
  }
  cmb::Column out(3);
  for (size_t vertex = 0; vertex < positions.size(); ++vertex) {
    const auto found = summed.find(keyOf(positions.vec3(vertex), kSamePlace));
    out.push(found != summed.end() ? found->second : Vec3{0.0, 1.0, 0.0});
  }
  return out;
}

std::vector<CardCorner> cornersOf(const cmb::Model &model, const cmb::Shape &shape,
                                  const Vec2 &size, Triangles triangles) {
  const auto positions = model.vertices(shape, cmb::Slice::Position);
  const auto coordinates = model.vertices(shape, cmb::Slice::Tex0);
  if (!positions || !coordinates) {
    throw std::runtime_error(model.name + ": a vine card without positions and coordinates");
  }
  auto normals = model.vertices(shape, cmb::Slice::Normal);
  if (!normals || normals->empty()) {
    normals = smoothNormals(*positions, triangles);
  }
  const cmb::Column colors = model.perVertex(shape, cmb::Slice::Color);
  // Each array runs from the shape's start to its slice's end: as long as the shortest holds.
  std::vector<CardCorner> out(
      std::min({positions->size(), normals->size(), colors.size(), coordinates->size()}));
  for (size_t vertex = 0; vertex < out.size(); ++vertex) {
    const auto [u, v] = coordinates->vec2(vertex);
    out[vertex] = {positions->vec3(vertex),
                   unit(normals->vec3(vertex)),
                   colors.at<4>(vertex),
                   {u * size[0], (1 - v) * size[1]}};
  }
  return out;
}

// A scene's climbable collision walls.
class ClimbableWalls {
public:
  explicit ClimbableWalls(const Bytes &file) {
    const zsi::Scene scene = zsi::Scene::parse(file);
    const auto types = scene.surfaceTypes();
    for (const zsi::Polygon &polygon : scene.polygons) {
      if (polygon.surface >= types.size() ||
          ((types[polygon.surface][0] >> 21U) & 0x1FU) != kClimbWall) {
        continue;
      }
      const auto [a, b, c] = polygon.vertices();
      Wall wall;
      for (size_t axis = 0; axis < 3; ++axis) {
        const auto [low, high] = std::minmax(
            {scene.vertices.at(a)[axis], scene.vertices.at(b)[axis], scene.vertices.at(c)[axis]});
        wall.low[axis] = low - kOnWall;
        wall.high[axis] = high + kOnWall;
        wall.normal[axis] = static_cast<double>(polygon.normal[axis]) / zsi::kNormalOne;
      }
      wall.distance = polygon.distance;
      walls_.push_back(wall);
    }
  }

  // Whether a triangle with this middle lies on one.
  [[nodiscard]] bool holds(const Vec3 &middle) const {
    return std::ranges::any_of(walls_, [&](const Wall &wall) {
      for (size_t axis = 0; axis < 3; ++axis) {
        if (middle[axis] < wall.low[axis] || middle[axis] > wall.high[axis]) {
          return false;
        }
      }
      return std::fabs(dot(wall.normal, middle) + wall.distance) < kOnWall;
    });
  }

private:
  // SurfaceType_GetWallType, the surface's first word's bits 21 to 25.
  static constexpr uint32_t kClimbWall = 4;
  // A triangle's middle is this near the wall's plane, and inside its corners' box grown as much.
  static constexpr double kOnWall = 6.0;

  struct Wall {
    Vec3 normal{};
    double distance = 0.0;
    Vec3 low{};
    Vec3 high{};
  };
  std::vector<Wall> walls_;
};

Vec3 middleOf(const cmb::Column &positions, const cmb::Triangle &triangle) {
  Vec3 out{};
  for (size_t axis = 0; axis < 3; ++axis) {
    out[axis] = sum({positions[triangle[0]][axis], positions[triangle[1]][axis],
                     positions[triangle[2]][axis]}) /
                3;
  }
  return out;
}

// The model's mesh cut down to the triangles on `walls` (none without walls) whose middles are not
// all in `taken`, which gains them.
cmb::Model cutToWalls(const cmb::Model &model, size_t mesh, const ClimbableWalls *walls,
                      std::set<Key> &taken) {
  const cmb::Shape &shape = model.shapes.at(model.meshes[mesh].shape);
  std::map<cmb::Slice, cmb::Column> values;
  for (const cmb::Slice slice : cardSlices(model, shape)) {
    values.emplace(slice, model.perVertex(shape, slice));
  }
  const cmb::Column &positions = values.at(cmb::Slice::Position);
  std::vector<cmb::Triangle> kept;
  std::set<Key> middles;
  for (const cmb::Triangle &triangle : model.triangles(shape)) {
    const Vec3 middle = middleOf(positions, triangle);
    if (walls != nullptr && walls->holds(middle)) {
      kept.push_back(triangle);
      middles.insert(keyOf(middle, 1.0));
    }
  }
  if (std::ranges::includes(taken, middles)) {
    return cmb::Model::parse(model.withoutMesh(mesh));
  }
  taken.insert(middles.begin(), middles.end());
  cmb::Columns vertices;
  for (const auto &[slice, column] : values) {
    cmb::Column &out = vertices.emplace(slice, column.width()).first->second;
    for (const cmb::Triangle &triangle : kept) {
      for (const uint32_t corner : triangle) {
        out.push(column[corner]);
      }
    }
  }
  return withTriangles(model, mesh, vertices);
}

// A corner's triangles are one group, and a triangle's corners join theirs.
std::vector<Group> joined(std::span<const CardCorner> corners, Triangles triangles) {
  std::vector<size_t> parent(triangles.size());
  std::iota(parent.begin(), parent.end(), size_t{0});
  const auto root = [&](size_t number) {
    while (parent[number] != number) {
      parent[number] = parent[parent[number]];
      number = parent[number];
    }
    return number;
  };
  std::map<Key, size_t> first;
  for (size_t number = 0; number < triangles.size(); ++number) {
    for (const uint32_t corner : triangles[number]) {
      const Key key = keyOf(corners[corner].position, kSamePlace);
      parent[root(number)] = root(first.try_emplace(key, number).first->second);
    }
  }
  std::vector<Group> groups;
  std::map<size_t, size_t> places;
  for (size_t number = 0; number < triangles.size(); ++number) {
    const auto [place, fresh] = places.try_emplace(root(number), groups.size());
    if (fresh) {
      groups.emplace_back();
    }
    groups[place->second].push_back(number);
  }
  return groups;
}

std::optional<Face> climbableFace(const std::array<CardCorner, 3> &triangle) {
  constexpr double kNoFace = 1e-9;
  const auto &[a, b, c] = triangle;
  const Vec3 across = faceOf(a.position, b.position, c.position);
  if (length(across) < kNoFace) {
    return std::nullopt;
  }
  Face face;
  face.normal = unit(across);
  if (dot(face.normal, add(add(a.normal, b.normal), c.normal)) < 0) {
    face.normal = scale(face.normal, -1);
  }
  for (size_t corner = 0; corner < 3; ++corner) {
    face.corners[corner] = triangle[corner].position;
    const auto &color = triangle[corner].color;
    face.colors[corner] = {color[0], color[1], color[2]};
  }
  return face;
}

} // namespace

bool VineNames::patch(const std::string &texture) const {
  return patches && std::regex_search(texture, *patches);
}

bool VineNames::grown(const std::string &texture) const {
  return std::regex_search(texture, climbing) || patch(texture);
}

Card::Card(const cmb::Model &model, size_t mesh) {
  const cmb::Shape &shape = model.shapes.at(model.meshes.at(mesh).shape);
  const Texture &texture = textureOf(model, mesh);
  size = {static_cast<double>(texture.width), static_cast<double>(texture.height)};
  triangles = model.triangles(shape);
  corners = cornersOf(model, shape, size, triangles);
  groups = joined(corners, triangles);
}

std::array<CardCorner, 3> Card::triangle(size_t number) const {
  const auto &[a, b, c] = triangles[number];
  return {corners.at(a), corners.at(b), corners.at(c)};
}

bool Card::sprite(const Group &group) const {
  for (size_t axis = 0; axis < 2; ++axis) {
    double low = std::numeric_limits<double>::infinity();
    double high = -low;
    for (const size_t number : group) {
      for (const uint32_t corner : triangles[number]) {
        low = std::min(low, corners[corner].texel[axis]);
        high = std::max(high, corners[corner].texel[axis]);
      }
    }
    if ((high - low) / size[axis] >= kSpriteSpan) {
      return false;
    }
  }
  return true;
}

cmb::Slices cardSlices(const cmb::Model &model, const cmb::Shape &shape) {
  cmb::Slices out;
  for (const cmb::Slice slice : model.arrays(shape)) {
    if (slice == cmb::Slice::Position || slice == cmb::Slice::Normal ||
        slice == cmb::Slice::Color || slice == cmb::Slice::Tex0) {
      out.insert(slice);
    }
  }
  return out;
}

cmb::Model withTriangles(const cmb::Model &model, size_t mesh, const cmb::Columns &vertices) {
  cmb::Indices indices(vertices.at(cmb::Slice::Position).size());
  std::iota(indices.begin(), indices.end(), 0U);
  return cmb::Model::parse(model.withShape(model.meshes.at(mesh).shape, vertices, indices));
}

Bytes RoomModel::with(const cmb::Model &changed) const {
  return room.withModel(at, changed.data);
}

std::optional<RoomModel> roomModel(const Bytes &room) {
  zsi::Room parsed = zsi::Room::parse(room);
  const std::vector<size_t> models = parsed.models();
  if (models.empty()) {
    return std::nullopt;
  }
  cmb::Model model = cmb::Model::parse(parsed.from(models[0]));
  return RoomModel{std::move(parsed), models[0], std::move(model), models.size() == 1};
}

std::vector<size_t> cardsOf(const cmb::Model &model, const Wanted &wanted) {
  std::vector<size_t> out;
  for (size_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
    if (model.textureOf(model.meshes[mesh]) >= 0 && wanted(textureOf(model, mesh).name)) {
      out.push_back(mesh);
    }
  }
  return out;
}

const Texture &textureOf(const cmb::Model &model, size_t mesh) {
  return model.textures.at(static_cast<size_t>(model.textureOf(model.meshes.at(mesh))));
}

void forCards(const Files &rooms, const Wanted &wanted,
              const std::function<void(const cmb::Model &, size_t, const Texture &)> &visit) {
  for (const auto &[path, room] : rooms) {
    if (const auto found = roomModel(room)) {
      for (const size_t mesh : cardsOf(found->model, wanted)) {
        visit(found->model, mesh, textureOf(found->model, mesh));
      }
    }
  }
}

std::vector<std::vector<Face>> climbableCards(const Bytes &room, const VineNames &names) {
  std::vector<std::vector<Face>> out;
  const auto found = roomModel(room);
  if (!found) {
    return out;
  }
  for (const size_t mesh : cardsOf(found->model, [&](const std::string &name) {
         return names.grown(name);
       })) {
    const Card card(found->model, mesh);
    const bool patch = names.patch(textureOf(found->model, mesh).name);
    for (const Group &group : card.groups) {
      if (!patch && card.sprite(group)) {
        continue;
      }
      std::vector<Face> faces;
      for (const size_t number : group) {
        if (const auto face = climbableFace(card.triangle(number))) {
          faces.push_back(*face);
        }
      }
      if (!faces.empty()) {
        out.push_back(std::move(faces));
      }
    }
  }
  return out;
}

Files patchRooms(const Files &rooms, const Files &scenes, const VineNames &names) {
  Files out;
  std::map<std::string, std::set<Key>> taken;
  std::map<std::string, ClimbableWalls> walls;
  for (const auto &[path, room] : rooms) {
    const auto found = roomModel(room);
    if (!found || !found->alone) {
      continue;
    }
    const std::vector<size_t> meshes = cardsOf(found->model, [&](const std::string &name) {
      return names.patch(name);
    });
    const auto scene = zsi::sceneOf(path);
    if (meshes.empty() || !scene) {
      continue;
    }
    if (const auto file = scenes.find(*scene); file != scenes.end()) {
      walls.try_emplace(*scene, file->second);
    }
    const auto climbable = walls.find(*scene);
    cmb::Model model = found->model;
    // From the last: a mesh left out moves those after it.
    for (const size_t mesh : meshes | std::views::reverse) {
      model = cutToWalls(model, mesh, climbable != walls.end() ? &climbable->second : nullptr,
                         taken[*scene]);
    }
    out.emplace(path, found->with(model));
  }
  return out;
}

} // namespace z3d::setup::vegetation
