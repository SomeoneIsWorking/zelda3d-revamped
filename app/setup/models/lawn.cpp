#include "models/lawn.hpp"

#include "base/present.hpp"
#include "base/python_random.hpp"
#include "base/work.hpp"
#include "formats/etc1.hpp"
#include "formats/pica_texture.hpp"
#include "models/cmb.hpp"
#include "models/ground_uv.hpp"
#include "models/zsi.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace z3d::setup::lawn {
namespace {

using cmb::Slice;
using std::numbers::pi;

// Ground (square world units) to a tuft.
constexpr double kTuftArea = 400.0;
constexpr double kSteepest = 35 * (pi / 180);
// A green texture's green channel outweighs red and blue by this much.
constexpr double kGreen = 1.1;
// A table's cell side, in world units.
constexpr double kCell = 128.0;

struct Range {
  double low;
  double high;
};
double drawn(PythonRandom &pick, Range range) {
  return pick.uniform(range.low, range.high);
}

// Blades a tuft, standing within this radius; each this high and this wide at its root (world
// units), its tip leaning out by a share of its height.
constexpr int kBlades = 80;
constexpr double kRadius = 9.0;
constexpr Range kHeight{5.0, 13.0};
constexpr Range kWidth{1.2, 2.4};
constexpr Range kLean{0.2, 0.6};
// A blade's shade at its root and its tip: lighter up, so it reads against its ground.
constexpr double kRootShade = 0.65;
constexpr double kTipShade = 1.3;
// The blades are this grey, so the lit tips stay under a colour's clamp at 1; the tufts' colours
// are that much brighter.
constexpr double kMarkerGrey = 1.0 / kTipShade;
// The side of the marker's white texture.
constexpr int kFlatSide = 8;

// The meshes of grass ground: opaque floors whose texture is green repeating ground.
std::vector<size_t> grassGround(const cmb::Model &model) {
  std::vector<size_t> out;
  for (size_t number = 0; number < model.meshes.size(); ++number) {
    const cmb::Mesh &mesh = model.meshes[number];
    const int slot = model.textureOf(mesh);
    const cmb::Shape &shape = model.shapes.at(mesh.shape);
    const Bytes record = model.materialEntry(mesh.material);
    if (slot < 0 || record[cmb::kMaterialBlend] != 0 || record[cmb::kMaterialAlphaTest] != 0) {
      continue;
    }
    const cmb::Slices arrays = model.arrays(shape);
    if (!cmb::includes(arrays, {Slice::Position, Slice::Tex0}) ||
        !cmb::includes({Slice::Position, Slice::Normal, Slice::Color, Slice::Tex0}, arrays)) {
      continue;
    }
    const Texture &texture = model.textures.at(static_cast<size_t>(slot));
    const auto mean = ground::meanColour(model, texture);
    if (mean && (*mean)[1] > kGreen * (*mean)[0] && (*mean)[1] > kGreen * (*mean)[2] &&
        ground::repeats(model, texture) &&
        ground::floor(model.column(shape, Slice::Position), model.triangles(shape))) {
      out.push_back(number);
    }
  }
  return out;
}

std::optional<cmb::Model> firstModel(View data) {
  const zsi::Room room = zsi::Room::parse(Bytes(data.begin(), data.end()));
  const std::vector<size_t> models = room.models();
  if (models.empty()) {
    return std::nullopt;
  }
  return cmb::Model::parse(room.from(models.front()));
}

// The point of a triangle's values at the shares b1 and b2 toward its second and third corner.
Vec3 within(const cmb::Column &values, const cmb::Triangle &corners, double b1, double b2) {
  const Vec3 p = values.at<3>(corners[0]);
  const Vec3 q = values.at<3>(corners[1]);
  const Vec3 r = values.at<3>(corners[2]);
  Vec3 out;
  for (size_t i = 0; i < 3; ++i) {
    out[i] = p[i] + b1 * (q[i] - p[i]) + b2 * (r[i] - p[i]);
  }
  return out;
}

// One blade: a leaning triangle from a root pair to a tip.
void blade(cmb::Columns &out, PythonRandom &pick, const Vec3 &root, double height) {
  const double half = drawn(pick, kWidth) / 2;
  const double facing = pick.uniform(0, pi);
  const Vec2 side{std::cos(facing), std::sin(facing)};
  const double lean = height * drawn(pick, kLean);
  const double toward = pick.uniform(0, 2 * pi);
  const auto corner = [&](const Vec3 &at, double shade) {
    out.at(Slice::Position).push(at);
    if (const auto colours = out.find(Slice::Color); colours != out.end()) {
      const double grey = std::min(1.0, kMarkerGrey * shade);
      colours->second.push({grey, grey, grey, 1.0});
    }
    if (const auto normals = out.find(Slice::Normal); normals != out.end()) {
      normals->second.push({0.0, 1.0, 0.0});
    }
    out.at(Slice::Tex0).push({0.5, 0.5});
  };
  corner({root[0] - side[0] * half, root[1], root[2] - side[1] * half}, kRootShade);
  corner({root[0] + side[0] * half, root[1], root[2] + side[1] * half}, kRootShade);
  corner({root[0] + std::cos(toward) * lean, root[1] + height, root[2] + std::sin(toward) * lean},
         kRootShade + (kTipShade - kRootShade));
}

struct Laid {
  // Tufts by room, in the scene's rooms' order.
  std::vector<size_t> counts;
  size_t total = 0;
  Bytes table;
};

} // namespace

std::vector<Tuft> tufts(View room, std::string_view seed) {
  std::vector<Tuft> out;
  const auto model = firstModel(room);
  if (!model) {
    return out;
  }
  PythonRandom pick(seed);
  const double steepest = std::cos(kSteepest);
  for (const size_t number : grassGround(*model)) {
    const cmb::Mesh &mesh = model->meshes[number];
    const cmb::Shape &shape = model->shapes[mesh.shape];
    const cmb::Column positions = model->column(shape, Slice::Position);
    const auto colours = model->vertices(shape, Slice::Color);
    const Vec3 mean = present(
        ground::meanColour(*model, model->textures[static_cast<size_t>(model->textureOf(mesh))]),
        "colour of a lawn's texture");
    // The faces to stand on, and their areas seen from above, added up one after the other.
    std::vector<cmb::Triangle> faces;
    std::vector<double> sums;
    Sum area;
    for (const cmb::Triangle &corners : model->triangles(shape)) {
      const Vec3 corner = positions.vec3(corners[0]);
      const Vec3 normal =
          cross(sub(positions.vec3(corners[1]), corner), sub(positions.vec3(corners[2]), corner));
      const double whole = hypot({normal[0], normal[1], normal[2]});
      if (whole == 0.0 || std::fabs(normal[1]) / whole < steepest) {
        continue;
      }
      const double seen = std::fabs(normal[1]) / 2;
      faces.push_back(corners);
      sums.push_back(sums.empty() ? seen : sums.back() + seen);
      area.add(seen);
    }
    if (faces.empty()) {
      continue;
    }
    std::vector<size_t> chosen(static_cast<size_t>(roundEven(area.value() / kTuftArea)));
    for (size_t &face : chosen) {
      face = pick.weighted(sums);
    }
    for (const size_t face : chosen) {
      double b1 = pick.random();
      double b2 = pick.random();
      if (b1 + b2 > 1) {
        b1 = 1 - b1;
        b2 = 1 - b2;
      }
      const Vec3 ground = colours ? within(*colours, faces[face], b1, b2) : Vec3{1.0, 1.0, 1.0};
      out.push_back({within(positions, faces[face], b1, b2),
                     {ground[0] * mean[0], ground[1] * mean[1], ground[2] * mean[2]}});
    }
  }
  return out;
}

Bytes table(const std::vector<Tuft> &tufts, std::string_view seed) {
  if (tufts.empty()) {
    throw std::invalid_argument("a table of no tufts");
  }
  Vec2 low{tufts[0].root[0], tufts[0].root[2]};
  Vec2 high = low;
  for (const Tuft &tuft : tufts) {
    low = {std::min(low[0], tuft.root[0]), std::min(low[1], tuft.root[2])};
    high = {std::max(high[0], tuft.root[0]), std::max(high[1], tuft.root[2])};
  }
  const auto cellAt = [](double at, double from) {
    return static_cast<size_t>(std::floor((at - from) / kCell));
  };
  const size_t columns = cellAt(high[0], low[0]) + 1;
  const size_t rows = cellAt(high[1], low[1]) + 1;
  if (columns > 0xFFFF || rows > 0xFFFF) {
    throw std::runtime_error("a lawn wider than its table counts");
  }
  std::vector<std::vector<const Tuft *>> cells(columns * rows);
  for (const Tuft &tuft : tufts) {
    cells[cellAt(tuft.root[2], low[1]) * columns + cellAt(tuft.root[0], low[0])].push_back(&tuft);
  }
  Bytes out;
  append(out, static_cast<uint32_t>(tufts.size()));
  append(out, static_cast<uint16_t>(columns));
  append(out, static_cast<uint16_t>(rows));
  append(out, static_cast<float>(low[0]));
  append(out, static_cast<float>(low[1]));
  append(out, static_cast<float>(kCell));
  uint32_t first = 0;
  append(out, first);
  for (const auto &cell : cells) {
    first += static_cast<uint32_t>(cell.size());
    append(out, first);
  }
  PythonRandom pick(seed);
  for (const auto &cell : cells) {
    for (const Tuft *tuft : cell) {
      for (const double axis : tuft->root) {
        append(out, static_cast<float>(axis));
      }
      for (const double channel : tuft->colour) {
        append(out, static_cast<uint8_t>(std::min(255.0, roundEven(255 * channel / kMarkerGrey))));
      }
      append(out, static_cast<uint8_t>(pick.below(256)));
    }
  }
  return out;
}

Bytes marker(View room) {
  const cmb::Model model = present(firstModel(room), "model in a room with a lawn");
  const size_t number = grassGround(model).at(0);
  const cmb::Mesh &mesh = model.meshes[number];
  cmb::Part part{number,
                 model.materialEntry(mesh.material),
                 cmb::columnsFor(model.arrays(model.shapes[mesh.shape])),
                 {}};
  part.material[cmb::kMaterialCull] = cmb::kCullNone;
  PythonRandom pick(uint32_t{0});
  for (int i = 0; i < kBlades; ++i) {
    const double reach = kRadius * std::sqrt(pick.random());
    const double turn = pick.uniform(0, 2 * pi);
    const double height = drawn(pick, kHeight);
    blade(part.vertices, pick, {reach * std::cos(turn), 0.0, reach * std::sin(turn)}, height);
  }
  for (uint32_t index = 0; index < 3 * kBlades; ++index) {
    part.indices.push_back(index);
  }
  const uint32_t format = model.textures[static_cast<size_t>(model.textureOf(mesh))].format;
  const Bytes white = etc1::encode(Image({kFlatSide, kFlatSide}, 4, 255), format == pica::kEtc1A4);
  return cmb::Model::parse(model.alone({std::move(part)}))
      .withImage(0, {kFlatSide, kFlatSide}, 1, white);
}

Lawns lawns(const Files &rooms, const std::map<std::string, int> &ids) {
  using Room = Files::value_type;
  std::map<std::string, std::vector<const Room *>> scenes;
  for (const Room &room : rooms) {
    scenes[zsi::sceneOfRoom(room.first)].push_back(&room);
  }
  const std::vector<Laid> laid = each(scenes, [](const auto &scene) {
    Laid made;
    std::vector<Tuft> all;
    for (const Room *room : scene.second) {
      const std::vector<Tuft> found = tufts(room->second, room->first);
      made.counts.push_back(found.size());
      all.insert(all.end(), found.begin(), found.end());
    }
    made.total = all.size();
    if (!all.empty()) {
      made.table = table(all, scene.first);
    }
    return made;
  });
  // The marker wears the lawn of the room with the most; of equal ones, the first by path.
  std::map<std::string_view, std::pair<size_t, const Room *>> counts;
  Lawns out;
  auto made = laid.begin();
  for (const auto &[scene, itsRooms] : scenes) {
    for (size_t i = 0; i < itsRooms.size(); ++i) {
      counts[itsRooms[i]->first] = {made->counts[i], itsRooms[i]};
    }
    if (made->total != 0) {
      const auto id = ids.find(scene);
      if (id == ids.end()) {
        throw std::runtime_error(scene + ": not in the game's scene table");
      }
      out.files["grass/" + std::to_string(id->second) + ".bin"] = made->table;
      out.scenes.insert(id->second);
      out.lines.push_back(scene + " (scene " + std::to_string(id->second) +
                          "): " + std::to_string(made->total) + " tufts, " +
                          std::to_string(made->table.size()) + " bytes");
    }
    ++made;
  }
  std::pair<size_t, const Room *> most{};
  for (const auto &[path, count] : counts) {
    if (count.first > most.first) {
      most = count;
    }
  }
  if (most.second != nullptr) {
    out.files["grass/marker.cmb"] = marker(most.second->second);
  }
  return out;
}

} // namespace z3d::setup::lawn
