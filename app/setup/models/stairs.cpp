#include "models/stairs.hpp"

#include "base/present.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <ranges>
#include <set>

namespace z3d::setup::stairs {
namespace {

using cmb::Slice;

// Normals are stored as signed bytes.
constexpr double kNormalSteps = 127;

struct Flat {
  cmb::Columns vertices;
  cmb::Indices indices;
};
// The faces' vertices, each once, with the faces' normals. `extras` names what a corner's extra
// holds, in order.
Flat flat(const std::vector<Face> &faces, const std::vector<Slice> &extras) {
  cmb::Slices slices{Slice::Position, Slice::Normal};
  slices.insert(extras.begin(), extras.end());
  Flat out{cmb::columnsFor(slices), {}};
  std::map<std::vector<int64_t>, uint32_t> seen;
  for (const Face &face : faces) {
    const Vec3 n =
        cross(sub(face[1].position, face[0].position), sub(face[2].position, face[0].position));
    if (length(n) < 1e-4) {
      continue;
    }
    const Vec3 normal = unit(n);
    for (const Corner &corner : face) {
      std::vector<int64_t> key;
      for (const double axis : corner.position) {
        key.push_back(keyOf(axis));
      }
      for (const double axis : normal) {
        key.push_back(static_cast<int64_t>(roundEven(axis * kNormalSteps)));
      }
      const auto values = std::span(corner.extra.values).first(corner.extra.size);
      for (const double value : values) {
        key.push_back(keyOf(value));
      }
      const auto [place, first] =
          seen.try_emplace(std::move(key), static_cast<uint32_t>(seen.size()));
      if (first) {
        out.vertices.at(Slice::Position).push(corner.position);
        out.vertices.at(Slice::Normal).push(normal);
        size_t at = 0;
        for (const Slice slice : extras) {
          out.vertices.at(slice).push(values.subspan(at, cmb::widthOf(slice)));
          at += cmb::widthOf(slice);
        }
      }
      out.indices.push_back(place->second);
    }
  }
  return out;
}

Shape shapeOf(const cmb::Model &model, size_t index, const cmb::Model &source, size_t texture,
              const Profile &steps) {
  const cmb::Shape &shape = model.shapes.at(index);
  const cmb::Slices arrays = model.arrays(shape);
  if (!cmb::includes(arrays, {Slice::Position, Slice::Tex0})) {
    throw std::runtime_error(source.textures[texture].name + ": shape " + std::to_string(index) +
                             " has no positions or texture coordinates of its own");
  }
  const cmb::Column positions = model.column(shape, Slice::Position);
  std::vector<cmb::Column> columns;
  Shape out{model, index, {}, {}, {}, model.triangles(shape), steps, source, texture};
  // Slices hold the vertices of every later shape too; the shape's own are the shortest run.
  size_t count = positions.size();
  for (const Slice slice : arrays) {
    if (slice != Slice::Position && slice != Slice::Normal) {
      out.extras.push_back(slice);
      columns.push_back(model.column(shape, slice));
      count = std::min(count, columns.back().size());
    }
  }
  for (size_t i = 0; i < count; ++i) {
    out.positions.push_back(positions.vec3(i));
    Extra &extra = out.packed.emplace_back();
    for (const cmb::Column &column : columns) {
      for (const double value : column[i]) {
        extra.push(value);
      }
    }
  }
  return out;
}

// The model with every stair-textured shape drawn in `style`, and the textures it stepped.
std::pair<Bytes, std::vector<std::string>> rebuilt(const cmb::Model &model, const std::regex &named,
                                                   Paints &paints, const Style &style) {
  const std::vector<std::pair<size_t, size_t>> found = stairShapes(model, named);
  // Read before any shape or texture changes: two shapes can share one texture.
  std::map<size_t, Paint> paint;
  for (const auto &[shape, texture] : found) {
    paint.insert_or_assign(texture, paints.of(model, texture));
  }
  Bytes data = model.data;
  std::vector<std::string> names;
  std::set<size_t> stepped;
  for (const auto &[index, texture] : found) {
    const cmb::Model current = cmb::Model::parse(data);
    const Shape shape = shapeOf(current, index, model, texture, paint.at(texture).profile);
    const auto faces = style.faces(shape);
    if (!faces) {
      continue;
    }
    Flat drawn = flat(*faces, shape.extras);
    // A shape its material draws unlit has no normals (the Forest and Spirit Temples' flights).
    if (!current.arrays(current.shapes[index]).contains(Slice::Normal)) {
      drawn.vertices.erase(Slice::Normal);
    }
    data = current.withShape(index, drawn.vertices, drawn.indices);
    names.push_back(model.textures[texture].name);
    stepped.insert(texture);
  }
  for (const size_t texture : stepped) {
    data = style.retextured(std::move(data), model, texture, paint.at(texture));
  }
  return {std::move(data), std::move(names)};
}

} // namespace

std::optional<size_t> Shape::slot(Slice slice) const {
  size_t at = 0;
  for (const Slice extra : extras) {
    if (extra == slice) {
      return at;
    }
    at += cmb::widthOf(extra);
  }
  return std::nullopt;
}

size_t Shape::uvSlot() const {
  return present(slot(Slice::Tex0), "texture coordinates in a stair shape");
}

bool Painted::clearsUnder(const Ramp & /*ramp*/) const {
  return true;
}

std::optional<std::vector<Face>> Painted::faces(const Shape &shape) const {
  const size_t slot = shape.uvSlot();
  std::vector<Vec2> uvs;
  uvs.reserve(shape.packed.size());
  for (const Extra &extra : shape.packed) {
    uvs.push_back({extra.values[slot], extra.values[slot + 1]});
  }
  uvs = resized(shape.positions, std::move(uvs), shape.triangles, shape.steps, rise());
  std::vector<Extra> packed = shape.packed;
  for (size_t i = 0; i < packed.size(); ++i) {
    packed[i].values[slot + 1] = uvs[i][1];
  }
  return Fold(shape.positions, packed, uvs, shape.triangles, shape.steps, slot).drawn();
}

Bytes Painted::retextured(Bytes data, const cmb::Model & /*source*/, size_t /*texture*/,
                          const Paint & /*paint*/) const {
  return data;
}

std::vector<Tread> Painted::floor(const std::vector<Footing> &footings,
                                  const std::vector<Ramp> & /*drawn*/) const {
  struct Group {
    Profile steps;
    std::vector<Vec3> positions;
    std::vector<Extra> sources;
    std::vector<Vec2> uvs;
    std::vector<cmb::Triangle> triangles;
  };
  std::vector<Group> groups;
  for (const Footing &footing : footings) {
    auto group = std::ranges::find(groups, footing.ramp->profile, &Group::steps);
    if (group == groups.end()) {
      groups.push_back({footing.ramp->profile, {}, {}, {}, {}});
      group = groups.end() - 1;
    }
    Extra source;
    source.push(static_cast<double>(footing.source));
    for (const auto &triangle : fan(footing.over)) {
      const auto first = static_cast<uint32_t>(group->positions.size());
      group->triangles.push_back({first, first + 1, first + 2});
      for (const Vec3 &corner : triangle) {
        group->positions.push_back(corner);
        group->sources.push_back(source);
        group->uvs.push_back(footing.ramp->uv(corner[0], corner[2]));
      }
    }
  }
  std::vector<Tread> out;
  for (const Group &group : groups) {
    const Fold fold(group.positions, group.sources, group.uvs, group.triangles, group.steps,
                    std::nullopt);
    for (const Face &face : fold.floor()) {
      out.push_back({static_cast<size_t>(roundEven(face[0].extra.values[0])),
                     {face[0].position, face[1].position, face[2].position}});
    }
  }
  return out;
}

Stepped steppedRoom(const Bytes &room, const std::regex &named, Paints &paints,
                    const Style &style) {
  Stepped out{room, {}};
  const zsi::Room parsed = zsi::Room::parse(room);
  // The last model first: a changed one moves only what follows it.
  for (const size_t at : std::views::reverse(parsed.models())) {
    const auto [model, names] = rebuilt(cmb::Model::parse(parsed.from(at)), named, paints, style);
    if (!names.empty()) {
      out.room = zsi::Room::parse(std::move(out.room)).withModel(at, model);
      out.textures.insert(out.textures.end(), names.begin(), names.end());
    }
  }
  return out;
}

std::vector<Ramp> roomRamps(const Bytes &room, const std::regex &named, Paints &paints,
                            double rise) {
  std::vector<Ramp> out;
  const zsi::Room parsed = zsi::Room::parse(room);
  for (const size_t at : parsed.models()) {
    const cmb::Model model = cmb::Model::parse(parsed.from(at));
    const Vec3 centre = parsed.centreOf(at);
    for (const auto &[shape, texture] : stairShapes(model, named)) {
      for (const auto &[triangle, ramp] :
           shapeRamps(model, shape, paints.of(model, texture).profile, rise)) {
        out.push_back(ramp.moved(centre));
      }
    }
  }
  return out;
}

} // namespace z3d::setup::stairs
