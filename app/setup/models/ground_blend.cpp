#include "models/ground_blend.hpp"

#include "base/present.hpp"
#include "models/ground_floors.hpp"
#include "models/zsi.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <iterator>

namespace z3d::setup::ground {
namespace {

using cmb::Slice;

// How far the ground reaches over the other floor, in the ground's texels.
constexpr double kWidthTexels = 16;
// Rows of the strip across its width; the fade is smooth across them.
constexpr uint32_t kRows = 4;
// A culled entry around 0 that is never out of view.
constexpr double kEverywhere = 10000.0;

// The floor's shape cannot carry a strip.
struct Unfit : std::runtime_error {
  using std::runtime_error::runtime_error;
};

double fade(uint32_t step) {
  const double s = static_cast<double>(step) / kRows;
  return 1 - s * s * (3 - 2 * s);
}

// The function of x, z that is `values` at a triangle's corners, on their plane.
class Affine {
public:
  Affine(const Floor &floor, const cmb::Triangle &corners, const cmb::Column &values)
      : a_(floor.positions.vec3(corners[0])), b_(floor.positions.vec3(corners[1])),
        c_(floor.positions.vec3(corners[2])), det_(turning(a_, b_, c_)),
        values_{values[corners[0]], values[corners[1]], values[corners[2]]} {
  }
  template <size_t N> [[nodiscard]] std::array<double, N> at(double x, double z) const {
    const double b1 = ((x - a_[0]) * (c_[2] - a_[2]) - (c_[0] - a_[0]) * (z - a_[2])) / det_;
    const double b2 = ((b_[0] - a_[0]) * (z - a_[2]) - (x - a_[0]) * (b_[2] - a_[2])) / det_;
    std::array<double, N> out;
    for (size_t i = 0; i < N; ++i) {
      const double from = values_[0][i];
      out[i] = from + b1 * (values_[1][i] - from) + b2 * (values_[2][i] - from);
    }
    return out;
  }

private:
  Vec3 a_;
  Vec3 b_;
  Vec3 c_;
  double det_;
  std::array<std::span<const double>, 3> values_;
};

// Which way each run's strip leaves it: into the other floor, and at a corner of two runs between
// their ways.
class Ways {
public:
  explicit Ways(std::span<const Run> runs) {
    for (const Run &run : runs) {
      const double nx = run.end[2] - run.start[2];
      const double nz = run.start[0] - run.end[0];
      const double length = hypot({nx, nz});
      std::array<Vec3, 3> far;
      for (size_t i = 0; i < 3; ++i) {
        far[i] = run.other->positions.vec3(run.beyond[i]);
      }
      const double cx = sum({far[0][0], far[1][0], far[2][0]}) / 3;
      const double cz = sum({far[0][2], far[1][2], far[2][2]}) / 3;
      const double sign = (cx - run.start[0]) * nx + (cz - run.start[2]) * nz > 0 ? 1 : -1;
      const Vec2 way{sign * nx / length, sign * nz / length};
      ways_.push_back(way);
      for (const Vec3 &point : {run.start, run.end}) {
        Vec2 &total = corners_[cornerOf(point)];
        total[0] += way[0];
        total[1] += way[1];
      }
    }
  }
  [[nodiscard]] Vec2 at(size_t run, const Vec3 &point) const {
    const Vec2 &way = ways_[run];
    const Vec2 &total = corners_.at(cornerOf(point));
    const double length = hypot({total[0], total[1]});
    if (length < 1e-6) {
      return way;
    }
    const double dx = total[0] / length;
    const double dz = total[1] / length;
    // A mitre keeps the strip's width where the edge turns.
    const double cosine = std::max(dx * way[0] + dz * way[1], 0.5);
    return {dx / cosine, dz / cosine};
  }

private:
  using Corner = std::array<int64_t, 2>;
  static Corner cornerOf(const Vec3 &point) {
    return {static_cast<int64_t>(roundEven(point[0] / kOnEdge)),
            static_cast<int64_t>(roundEven(point[2] / kOnEdge))};
  }
  std::vector<Vec2> ways_;
  std::map<Corner, Vec2> corners_;
};

struct Strip {
  cmb::Columns vertices;
  cmb::Indices indices;
};

// The ground continued over `runs`, with the values `arrays` names.
Strip stripOver(const Floor &ground, std::span<const Run> runs, const cmb::Slices &arrays) {
  if (!cmb::includes(arrays, {Slice::Position, Slice::Color, Slice::Tex0})) {
    std::string names;
    for (const Slice slice : arrays) {
      names += (names.empty() ? "" : ", ") + std::string(cmb::nameOf(slice));
    }
    throw Unfit("a strip's shape needs position, colour and tex0 arrays, not " + names);
  }
  const double width =
      kWidthTexels * present(ground.unitsPerTexel, "scale of the ground's texture");
  const Ways ways(runs);
  Strip out{cmb::columnsFor({Slice::Position, Slice::Normal, Slice::Color, Slice::Tex0}), {}};
  cmb::Column &positions = out.vertices.at(Slice::Position);
  for (size_t number = 0; number < runs.size(); ++number) {
    const Run &run = runs[number];
    const Floor &other = *run.other;
    const Vec2 start = ways.at(number, run.start);
    const Vec2 end = ways.at(number, run.end);
    const Affine coordinates(ground, run.inside, ground.coordinates);
    const Vec3 along = sub(run.start, run.end);
    const auto pieces = static_cast<uint32_t>(
        std::max(1.0, std::ceil(hypot({along[0], along[1], along[2]}) / width)));
    const auto first = static_cast<uint32_t>(positions.size());
    for (uint32_t piece = 0; piece <= pieces; ++piece) {
      const double t = static_cast<double>(piece) / pieces;
      Vec3 base;
      Vec3 edgeColour;
      for (size_t i = 0; i < 3; ++i) {
        base[i] = run.start[i] + t * (run.end[i] - run.start[i]);
        edgeColour[i] = run.colours[0][i] + t * (run.colours[1][i] - run.colours[0][i]);
      }
      const Vec2 way{start[0] + t * (end[0] - start[0]), start[1] + t * (end[1] - start[1])};
      for (uint32_t step = 0; step <= kRows; ++step) {
        const double x = base[0] + way[0] * width * step / kRows;
        const double z = base[2] + way[1] * width * step / kRows;
        const cmb::Triangle under = other.under(x, z).value_or(run.beyond);
        const double y = step != 0 ? Affine(other, under, other.positions).at<3>(x, z)[1] : base[1];
        const Vec3 colour =
            step != 0 ? Affine(other, under, other.colours).at<3>(x, z) : edgeColour;
        const auto held = [](double value) {
          return std::min(std::max(value, 0.0), 1.0);
        };
        positions.push({x, y, z});
        out.vertices.at(Slice::Normal).push(Affine(other, under, other.normals).at<3>(x, z));
        out.vertices.at(Slice::Color)
            .push({held(colour[0]), held(colour[1]), held(colour[2]), fade(step)});
        out.vertices.at(Slice::Tex0).push(coordinates.at<2>(x, z));
      }
    }
    // The strip winds as the ground does: the copied material culls the other face.
    const auto turns = [](const cmb::Column &from, const cmb::Triangle &corners) {
      return turning(from.vec3(corners[0]), from.vec3(corners[1]), from.vec3(corners[2])) > 0;
    };
    const bool turned = turns(ground.positions, run.inside) !=
                        turns(positions, {first, first + kRows + 1, first + 1});
    for (uint32_t piece = 0; piece < pieces; ++piece) {
      for (uint32_t step = 0; step < kRows; ++step) {
        const uint32_t p = first + piece * (kRows + 1) + step;
        const uint32_t q = p + kRows + 1;
        const cmb::Indices two = turned ? cmb::Indices{p, p + 1, q, p + 1, q + 1, q}
                                        : cmb::Indices{p, q, p + 1, p + 1, q, q + 1};
        out.indices.insert(out.indices.end(), two.begin(), two.end());
      }
    }
  }
  std::erase_if(out.vertices, [&](const auto &column) {
    return !arrays.contains(column.first);
  });
  return out;
}

// The strip over `runs` as models of their own in the floor's layout, halved until each fits its
// 16-bit ranges.
void alone(const cmb::Model &model, size_t mesh, const Bytes &material, const Floor &ground,
           std::span<const Run> runs, std::vector<zsi::Entry> &out) {
  Strip strip = stripOver(ground, runs, model.arrays(model.shapes.at(model.meshes.at(mesh).shape)));
  try {
    out.push_back(
        {{0.0, 0.0, 0.0},
         kEverywhere,
         model.alone({{mesh, material, std::move(strip.vertices), std::move(strip.indices)}})});
    return;
  } catch (const cmb::ModelFull &) {
    if (runs.size() < 2) {
      throw;
    }
  }
  alone(model, mesh, material, ground, runs.first(runs.size() / 2), out);
  alone(model, mesh, material, ground, runs.subspan(runs.size() / 2), out);
}

// The room with the strip over `runs` in the model of the floor `other`; how it is held is added
// to `line`.
Bytes withStrip(const zsi::Room &room, const Floor &ground, const Floor &other,
                std::span<const Run> runs, std::string &line) {
  const cmb::Mesh &source = ground.parsed->meshes[ground.mesh];
  const auto [data, slot] =
      cmb::Model::parse(room.from(other.model))
          .withTexture(*ground.parsed, static_cast<size_t>(ground.parsed->textureOf(source)));
  const cmb::Model model = cmb::Model::parse(data);
  const size_t shape = model.meshes.at(other.mesh).shape;
  const Strip strip = stripOver(ground, runs, model.arrays(model.shapes.at(shape)));
  const Bytes material = cmb::decal(
      cmb::bound(ground.parsed->materialEntry(source.material), 0, static_cast<int>(slot)));
  try {
    return room.withModel(other.model,
                          model.withMesh(shape, material, strip.vertices, strip.indices));
  } catch (const cmb::ModelFull &full) {
    // The floor's model has no 16-bit room left (Hyrule Field, Lon Lon Ranch): the strip is a model
    // of its own in a culled entry after the room's, drawn after its floors. Centred at 0, as the
    // game moves an entry's model to its centre (issue 0013).
    std::vector<zsi::Entry> entries;
    alone(model, other.mesh, material, ground, runs, entries);
    line += ", in " + std::to_string(entries.size()) + " culled entries (" + full.what() + ")";
    return room.withEntries(entries);
  }
}

} // namespace

Faded fadedScene(const Files &rooms) {
  std::vector<Floor> floors;
  for (const auto &[room, data] : rooms) {
    std::ranges::move(floorsOf(room, data), std::back_inserter(floors));
  }
  const std::vector<Border> borders(floors.begin(), floors.end());
  // One strip for each ground and the floor it lies on.
  struct Meeting {
    size_t other;
    size_t ground;
    std::vector<Run> runs;
  };
  std::vector<Meeting> meetings;
  for (size_t g = 0; g < floors.size(); ++g) {
    const Floor &ground = floors[g];
    for (size_t o = 0; ground.ground && o < floors.size(); ++o) {
      const Floor &other = floors[o];
      // Two grounds meeting fade one way: the larger over the smaller, of equal ones the first.
      if (o == g || other.texture == ground.texture ||
          (other.ground && (other.area > ground.area || (other.area == ground.area && o < g)))) {
        continue;
      }
      Meeting meeting{o, g, {}};
      borders[g].runsOn(borders[o], meeting.runs);
      if (!meeting.runs.empty()) {
        meetings.push_back(std::move(meeting));
      }
    }
  }
  // Later models first, so earlier offsets in a room stay valid.
  std::ranges::sort(meetings, [&](const Meeting &a, const Meeting &b) {
    const Floor &one = floors[a.other];
    const Floor &two = floors[b.other];
    return std::tie(one.room, two.model, a.other, a.ground) <
           std::tie(two.room, one.model, b.other, b.ground);
  });
  Faded out;
  for (const Meeting &meeting : meetings) {
    const Floor &ground = floors[meeting.ground];
    const Floor &other = floors[meeting.other];
    std::string line = other.room + ": " + ground.textureName + " faded over " + other.textureName +
                       ", " + std::to_string(meeting.runs.size()) + " edges";
    const auto changed = out.rooms.find(other.room);
    const zsi::Room room =
        zsi::Room::parse(changed != out.rooms.end() ? changed->second : rooms.at(other.room));
    const auto refused = [&](const std::runtime_error &why) {
      line += std::string(": not drawn, ") + why.what();
    };
    try {
      out.rooms[other.room] = withStrip(room, ground, other, meeting.runs, line);
    } catch (const cmb::ModelFull &full) {
      refused(full);
    } catch (const cmb::TexturesOutside &outside) {
      refused(outside);
    } catch (const Unfit &unfit) {
      refused(unfit);
    }
    out.lines.push_back(std::move(line));
  }
  return out;
}

} // namespace z3d::setup::ground
