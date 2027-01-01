#include "models/zsi.hpp"

#include "base/present.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>

namespace z3d::setup::zsi {
namespace {

// Offsets in a file count from here, the end of its header.
constexpr size_t kBase = 0x10;
constexpr uint8_t kEnd = 0x14;
constexpr uint8_t kCollision = 0x03;
constexpr uint8_t kMesh = 0x0A;
constexpr uint8_t kMultiSetup = 0x18;
// Its second byte is the scene's camera type (R_SCENE_CAM_TYPE).
constexpr uint8_t kMiscSettings = 0x19;
// A mesh header of this type lists entries one by one: a centre (three s16), a radius (s16), then
// an opaque and a translucent model. The games ship one entry a room, centred at 0 in OoT3D but not
// in all of MM3D (three of Clock Town's sections); both draw an entry's models moved to its centre,
// read when the room loads (docs/issues/0013).
constexpr uint8_t kCulled = 2;
constexpr size_t kCulledEntry = 0x10;
constexpr std::array<size_t, 2> kEntryModels{0x08, 0x0C};
// An added model starts on this: its texture and index data keep their alignment.
constexpr size_t kModelAlign = 0x100;
constexpr size_t kModelSize = 0x04;

// Collision header fields; the counts' place differs by game (countsAt).
constexpr size_t kVertices = 0x18;
constexpr size_t kPolygons = 0x1C;
constexpr size_t kSurfaces = 0x20;
constexpr size_t kVertexSize = 6;
constexpr size_t kPolygonSize = 20;
// In the first corner's flags: actors pass through the triangle.
constexpr uint16_t kIgnoreEntity = 0x4000;
constexpr size_t kMostVertices = kVertexIndex + 1;

struct Command {
  uint8_t code = 0;
  uint8_t count = 0;
  uint32_t word = 0;
};

Command commandAt(View data, size_t at) {
  return {read<uint8_t>(data, at), read<uint8_t>(data, at + 1), read<uint32_t>(data, at + 4)};
}

bool holdsOffset(uint8_t code) {
  return code == 0x01 || code == kMesh || code == 0x0B || code == kMultiSetup;
}

bool majora(View data) {
  return read<uint8_t>(data, 3) == 9;
}

void requireZsi(View data) {
  const auto magic = read<std::array<uint8_t, 4>>(data, 0);
  if (magic[0] != 'Z' || magic[1] != 'S' || magic[2] != 'I' || (magic[3] != 1 && magic[3] != 9)) {
    throw std::runtime_error("not a room or scene file");
  }
}

// The vertex count, then the triangle count: MM3D's header has two more bytes before its bounds.
size_t countsAt(View data) {
  return majora(data) ? 0x0E : 0x0C;
}

bool isModel(View data, size_t at) {
  return at + 4 <= data.size() &&
         read<std::array<char, 4>>(data, at) == std::array{'c', 'm', 'b', ' '};
}

size_t entriesAt(View data, size_t header) {
  return kBase + read<uint32_t>(data, header + 4);
}

int16_t whole16(double value) {
  if (!(std::fabs(value) <= 0x7FFF)) {
    throw std::range_error("a coordinate past 16 bits");
  }
  return static_cast<int16_t>(value);
}

} // namespace

std::optional<std::string> sceneOf(std::string_view path) {
  constexpr std::string_view kSuffix = "_info.zsi";
  if (!path.ends_with(kSuffix) || !(path.starts_with("scene/") || path.starts_with("scenes/"))) {
    return std::nullopt;
  }
  const std::string_view stem = path.substr(0, path.size() - kSuffix.size());
  const size_t last = stem.find_last_not_of("0123456789");
  if (last == std::string_view::npos || last + 1 == stem.size() || stem[last] != '_' ||
      stem.substr(0, last).ends_with('/')) {
    return std::nullopt;
  }
  return std::string(stem.substr(0, last)) + std::string(kSuffix);
}

std::string sceneOfRoom(std::string_view path) {
  return present(sceneOf(path), "scene of " + std::string(path));
}

Room Room::parse(Bytes data) {
  requireZsi(data);
  Room room;
  std::set<size_t> pointers;
  std::vector<size_t> lists{kBase};
  std::set<size_t> seen;
  while (!lists.empty()) {
    size_t at = lists.back();
    lists.pop_back();
    if (!seen.insert(at).second) {
      continue;
    }
    while (true) {
      const Command command = commandAt(data, at);
      room.commands.push_back(at);
      if (command.code == kEnd) {
        break;
      }
      if (command.code == kMultiSetup) {
        for (size_t i = 0; i < command.count; ++i) {
          if (const auto setup = read<uint32_t>(data, kBase + command.word + i * 4); setup != 0) {
            lists.push_back(kBase + setup);
          }
        }
      }
      if (command.code == kMesh) {
        const size_t header = kBase + command.word;
        const size_t count = read<uint8_t>(data, header + 1);
        if (count > 1 && read<uint8_t>(data, header) != kCulled) {
          throw std::runtime_error("mesh header type " +
                                   std::to_string(read<uint8_t>(data, header)) + " with " +
                                   std::to_string(count) + " entries");
        }
        for (size_t i = 0; i < count; ++i) {
          for (const size_t field : kEntryModels) {
            const size_t pointer = entriesAt(data, header) + i * kCulledEntry + field;
            if (read<uint32_t>(data, pointer) != 0) {
              pointers.insert(pointer);
            }
          }
        }
      }
      at += 8;
    }
  }
  room.data = std::move(data);
  room.modelPointers.assign(pointers.begin(), pointers.end());
  return room;
}

std::vector<size_t> Room::models() const {
  std::vector<size_t> out;
  for (const size_t pointer : modelPointers) {
    if (const size_t at = kBase + read<uint32_t>(data, pointer); isModel(data, at)) {
      out.push_back(at);
    }
  }
  return out;
}

Vec3 Room::centreOf(size_t model) const {
  for (const size_t at : commands) {
    const Command command = commandAt(data, at);
    if (command.code != kMesh) {
      continue;
    }
    const size_t header = kBase + command.word;
    if (read<uint8_t>(data, header) != kCulled) {
      continue;
    }
    for (size_t i = 0; i < read<uint8_t>(data, header + 1); ++i) {
      const size_t entry = entriesAt(data, header) + i * kCulledEntry;
      for (const size_t field : kEntryModels) {
        if (kBase + read<uint32_t>(data, entry + field) == model) {
          return {static_cast<double>(read<int16_t>(data, entry)),
                  static_cast<double>(read<int16_t>(data, entry + 2)),
                  static_cast<double>(read<int16_t>(data, entry + 4))};
        }
      }
    }
  }
  return {};
}

size_t Room::meshHeader() const {
  for (const size_t at : commands) {
    if (const Command command = commandAt(data, at); command.code == kMesh) {
      return kBase + command.word;
    }
  }
  throw std::runtime_error("a room without a mesh header");
}

std::pair<std::optional<size_t>, std::optional<size_t>> Room::firstEntry() const {
  const size_t entry = entriesAt(data, meshHeader());
  const auto model = [&](size_t field) -> std::optional<size_t> {
    const auto word = read<uint32_t>(data, entry + field);
    if (word == 0 || !isModel(data, kBase + word)) {
      return std::nullopt;
    }
    return kBase + word;
  };
  return {model(kEntryModels[0]), model(kEntryModels[1])};
}

Bytes Room::withEntries(const std::vector<Entry> &entries) const {
  const size_t header = meshHeader();
  if (read<uint8_t>(data, header) != kCulled) {
    throw std::runtime_error("mesh header type " + std::to_string(read<uint8_t>(data, header)) +
                             ", not culled entries");
  }
  const size_t count = read<uint8_t>(data, header + 1);
  if (count + entries.size() > 0xFF) {
    throw std::runtime_error("a mesh header counts at most 255 entries");
  }
  Bytes rows;
  extend(rows, slice(data, entriesAt(data, header), count * kCulledEntry));
  Bytes out = data;
  for (const Entry &entry : entries) {
    pad(out, kModelAlign);
    for (const double axis : entry.centre) {
      append(rows, whole16(roundEven(axis)));
    }
    append(rows, whole16(std::min(static_cast<double>(0x7FFF), std::ceil(entry.radius))));
    append(rows, static_cast<uint32_t>(out.size() - kBase));
    append(rows, uint32_t{0});
    extend(out, entry.model);
  }
  pad(out, kCulledEntry);
  write(out, header + 1, static_cast<uint8_t>(count + entries.size()));
  write(out, header + 4, static_cast<uint32_t>(out.size() - kBase));
  extend(out, rows);
  return out;
}

Bytes Room::withModel(size_t model, View cmb) const {
  const size_t oldSize = read<uint32_t>(data, model + kModelSize);
  const size_t end = model + oldSize;
  // Modulo 2^32 where the model shrinks, as the words it is added to are.
  const auto grow = static_cast<uint32_t>(cmb.size() - oldSize);
  Bytes out;
  extend(out, slice(data, 0, model));
  extend(out, cmb);
  extend(out, from(end));

  std::set<size_t> words(modelPointers.begin(), modelPointers.end());
  for (const size_t at : commands) {
    const Command command = commandAt(data, at);
    if (holdsOffset(command.code)) {
      words.insert(at + 4);
    }
    if (command.code == kMultiSetup) {
      for (size_t i = 0; i < command.count; ++i) {
        words.insert(kBase + command.word + i * 4);
      }
    }
    if (command.code == kMesh) {
      words.insert(kBase + command.word + 4);
    }
  }
  for (const size_t at : words) {
    if (const auto value = read<uint32_t>(data, at); kBase + value >= end) {
      write(out, at >= end ? at + cmb.size() - oldSize : at, value + grow);
    }
  }
  return out;
}

Polygon Polygon::passedByActors() const {
  Polygon out = *this;
  out.corners[0] |= kIgnoreEntity;
  return out;
}

Polygon Polygon::over(const std::array<uint16_t, 3> &named,
                      const std::vector<Corner> &positions) const {
  using Whole = std::array<int64_t, 3>;
  const Corner &a = positions.at(named[0]);
  const auto from = [&](const Corner &corner) {
    return Whole{corner[0] - a[0], corner[1] - a[1], corner[2] - a[2]};
  };
  const Whole u = from(positions.at(named[1]));
  const Whole v = from(positions.at(named[2]));
  const Whole n{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
  __extension__ using Wide = __int128;
  const double length =
      std::pow(static_cast<double>(Wide{n[0]} * n[0] + Wide{n[1]} * n[1] + Wide{n[2]} * n[2]), 0.5);
  if (length == 0.0) {
    throw std::invalid_argument("a collision triangle without area");
  }
  Polygon out = *this;
  Sum along;
  for (size_t i = 0; i < 3; ++i) {
    const double unit = static_cast<double>(n[i]) / length;
    out.corners[i] = static_cast<uint16_t>(named[i] | (corners[i] & ~uint32_t{kVertexIndex}));
    out.normal[i] = static_cast<int16_t>(roundEven(unit * kNormalOne));
    along.add(unit * a[i]);
  }
  out.distance = static_cast<float>(-along.value());
  return out;
}

Scene Scene::parse(Bytes data) {
  requireZsi(data);
  Scene scene;
  size_t at = kBase;
  Command command = commandAt(data, at);
  for (; command.code != kCollision; command = commandAt(data, at)) {
    if (command.code == kEnd) {
      throw std::runtime_error("scene without collision");
    }
    if (command.code == kMiscSettings) {
      scene.cameraTypeAtCollision = command.count;
    }
    at += 8;
  }
  scene.header = kBase + command.word;
  const size_t counts = scene.header + countsAt(data);
  const size_t verticesAt = kBase + read<uint32_t>(data, scene.header + kVertices);
  const size_t polygonsAt = kBase + read<uint32_t>(data, scene.header + kPolygons);
  scene.vertices.resize(read<uint16_t>(data, counts));
  for (size_t i = 0; i < scene.vertices.size(); ++i) {
    const auto stored = read<std::array<int16_t, 3>>(data, verticesAt + i * kVertexSize);
    scene.vertices[i] = {stored[0], stored[1], stored[2]};
  }
  // One more word stands before the normal in OoT3D, after it (always zero) in MM3D.
  const size_t normalAt = majora(data) ? 8 : 10;
  const size_t wordAt = majora(data) ? 14 : 8;
  scene.polygons.resize(read<uint16_t>(data, counts + 2));
  for (size_t i = 0; i < scene.polygons.size(); ++i) {
    const View stored = slice(data, polygonsAt + i * kPolygonSize, kPolygonSize);
    scene.polygons[i] = {read<uint16_t>(stored, 0), read<std::array<uint16_t, 3>>(stored, 2),
                         read<std::array<int16_t, 3>>(stored, normalAt), read<float>(stored, 16),
                         read<int16_t>(stored, wordAt)};
  }
  scene.data = std::move(data);
  return scene;
}

std::vector<std::array<uint32_t, 2>> Scene::surfaceTypes() const {
  std::vector<std::array<uint32_t, 2>> out(read<uint16_t>(data, header + countsAt(data) + 4));
  const size_t at = kBase + read<uint32_t>(data, header + kSurfaces);
  for (size_t i = 0; i < out.size(); ++i) {
    out[i] = read<std::array<uint32_t, 2>>(data, at + 8 * i);
  }
  return out;
}

std::pair<Corner, Corner> Scene::bounds() const {
  const auto words = read<std::array<int16_t, 6>>(data, header + countsAt(data) - 12);
  return {{words[0], words[1], words[2]}, {words[3], words[4], words[5]}};
}

Bytes Scene::withCollision(const std::vector<Corner> &newVertices,
                           const std::vector<Polygon> &newPolygons) const {
  if (newVertices.size() > kMostVertices) {
    throw std::runtime_error(std::to_string(newVertices.size()) +
                             " collision vertices; a triangle can name " +
                             std::to_string(kMostVertices));
  }
  if (newPolygons.size() > 0xFFFF) {
    throw std::runtime_error(std::to_string(newPolygons.size()) + " collision triangles");
  }
  Bytes out = data;
  pad(out, 4);
  const size_t verticesAt = out.size();
  for (const Corner &vertex : newVertices) {
    for (const int axis : vertex) {
      append(out, whole16(axis));
    }
  }
  pad(out, 4);
  const size_t polygonsAt = out.size();
  for (const Polygon &polygon : newPolygons) {
    append(out, polygon.surface);
    append(out, polygon.corners);
    if (majora(data)) {
      append(out, polygon.normal);
      append(out, polygon.word);
    } else {
      append(out, polygon.word);
      append(out, polygon.normal);
    }
    append(out, polygon.distance);
  }
  const size_t counts = header + countsAt(data);
  write(out, counts, static_cast<uint16_t>(newVertices.size()));
  write(out, counts + 2, static_cast<uint16_t>(newPolygons.size()));
  write(out, header + kVertices, static_cast<uint32_t>(verticesAt - kBase));
  write(out, header + kPolygons, static_cast<uint32_t>(polygonsAt - kBase));
  return out;
}

} // namespace z3d::setup::zsi
