#include "models/stairs.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <tuple>
#include <iterator>
#include <optional>

namespace z3d::setup::stairs {
namespace {

// A collision triangle's part over a drawn ramp is on it when it is this close above or below (N64
// units; collision vertices are integers).
constexpr double kOnRamp = 4.0;
// The steps reach this far below the lowest tread's height: integer corners, and the feet on it.
constexpr double kUnderTread = 1.0;

struct Placed {
  Box box;
  Ramp ramp;
};

// The scene's vertices and triangles as they are made.
class Making {
public:
  explicit Making(const zsi::Scene &scene) : scene_(scene), vertices_(scene.vertices) {
    for (size_t i = 0; i < vertices_.size(); ++i) {
      names_[vertices_[i]] = i;
    }
  }
  void keep(size_t source) {
    polygons_.push_back(scene_.polygons[source]);
  }
  // A triangle of the surface `source` has, on whole corners; dropped when they lie on a line.
  void add(const Corners &corners, size_t source, bool step) {
    std::array<uint16_t, 3> named{};
    std::array<zsi::Corner, 3> at{};
    for (size_t i = 0; i < 3; ++i) {
      for (size_t axis = 0; axis < 3; ++axis) {
        at[i][axis] = static_cast<int>(roundEven(corners[i][axis]));
      }
      const auto [place, first] = names_.try_emplace(at[i], vertices_.size());
      if (first) {
        vertices_.push_back(at[i]);
      }
      if (place->second > zsi::kVertexIndex) {
        throw std::runtime_error("a stepped scene has more collision vertices than a triangle "
                                 "can name");
      }
      named[i] = static_cast<uint16_t>(place->second);
    }
    if (onALine(at)) {
      return;
    }
    zsi::Polygon polygon = scene_.polygons[source].over(named, vertices_);
    // A riser is no wall to an actor: Link's feet rise with the floor from tread to tread. As
    // walls, the risers of a steep flight stack up to a ledge he jumps. On integer corners a narrow
    // riser leans, so this is every step face the game takes for a wall.
    if (step && std::abs(polygon.normal[1]) < std::cos(kMostSlope) * zsi::kNormalOne) {
      polygon = polygon.passedByActors();
    }
    polygons_.push_back(polygon);
  }
  void addAll(const Polygon &polygon, size_t source, bool step) {
    for (const Corners &triangle : fan(polygon)) {
      add(triangle, source, step);
    }
  }
  [[nodiscard]] Bytes made() const {
    return scene_.withCollision(vertices_, polygons_);
  }

private:
  static bool onALine(const std::array<zsi::Corner, 3> &at) {
    const auto &[a, b, c] = at;
    for (size_t i = 0; i < 3; ++i) {
      const size_t j = (i + 1) % 3;
      if (static_cast<int64_t>(b[i] - a[i]) * (c[j] - a[j]) !=
          static_cast<int64_t>(b[j] - a[j]) * (c[i] - a[i])) {
        return false;
      }
    }
    return true;
  }

  const zsi::Scene &scene_;
  std::vector<zsi::Corner> vertices_;
  std::map<zsi::Corner, size_t> names_;
  std::vector<zsi::Polygon> polygons_;
};

Polygon cornersOf(const zsi::Scene &scene, size_t polygon) {
  Polygon out;
  for (const size_t vertex : scene.polygons[polygon].vertices()) {
    const zsi::Corner &at = scene.vertices.at(vertex);
    out.push_back(
        {static_cast<double>(at[0]), static_cast<double>(at[1]), static_cast<double>(at[2])});
  }
  return out;
}

// A collision triangle cut at the outlines of the drawn ramps it lies on: its parts over them, each
// with its ramp, and the parts left beside them.
struct OverRamps {
  std::vector<std::pair<Polygon, const Ramp *>> on;
  std::vector<Polygon> rest;
};
OverRamps overRamps(const Polygon &corners, const std::vector<Placed> &drawn) {
  const Box mine = boxOf(corners);
  OverRamps out{{}, {corners}};
  for (const auto &[box, ramp] : drawn) {
    if (box.lowX >= mine.highX || box.highX <= mine.lowX || box.lowZ >= mine.highZ ||
        box.highZ <= mine.lowZ) {
      continue;
    }
    std::vector<Polygon> beside;
    for (Polygon &piece : out.rest) {
      auto [over, cut] = ramp.cut(piece);
      if (!over || std::ranges::any_of(*over, [&](const Vec3 &at) {
            return std::fabs(ramp.height(at[0], at[2]) - at[1]) > kOnRamp;
          })) {
        beside.push_back(std::move(piece));
      } else {
        out.on.emplace_back(*std::move(over), &ramp);
        std::ranges::move(cut, std::back_inserter(beside));
      }
    }
    out.rest = std::move(beside);
  }
  return out;
}

// A wall or ceiling triangle without its parts in the space the steps open under the ramps: between
// a ramp and one step below it the ROM had solid ground, and whatever ends there now stands in the
// way of feet on a tread. None when it has no part there.
std::optional<std::vector<Polygon>> clearOfSteps(const Polygon &corners,
                                                 const std::vector<const Placed *> &drawn) {
  const Box mine = boxOf(corners);
  std::vector<Polygon> pieces{corners};
  bool cleared = false;
  for (const Placed *placed : drawn) {
    const auto &[box, ramp] = *placed;
    if (box.lowX > mine.highX || box.highX < mine.lowX || box.lowZ > mine.highZ ||
        box.highZ < mine.lowZ) {
      continue;
    }
    std::vector<Polygon> kept;
    for (Polygon &piece : pieces) {
      auto [over, beside] = ramp.cut(piece);
      if (!over) {
        kept.push_back(std::move(piece));
        continue;
      }
      const double deep = ramp.rise() + kUnderTread;
      std::vector<double> under;
      std::vector<double> underTreads;
      for (const Vec3 &at : *over) {
        under.push_back(at[1] - ramp.height(at[0], at[2]));
        underTreads.push_back(under.back() + deep);
      }
      if (std::ranges::max(under) <= -deep || std::ranges::min(under) >= 0) {
        kept.push_back(std::move(piece));
        continue;
      }
      cleared = true;
      std::ranges::move(beside, std::back_inserter(kept));
      for (Polygon &part :
           std::array{halves(*over, underTreads).first, halves(*over, under).second}) {
        if (part.size() >= 3) {
          kept.push_back(std::move(part));
        }
      }
    }
    pieces = std::move(kept);
  }
  return cleared ? std::optional(std::move(pieces)) : std::nullopt;
}

// Triangles on whole corners, those of one plane joined into convex polygons: a tread cut into many
// pieces is one face again. The game keeps a list entry for every triangle in every cell of its
// grid, and the list is only so long.
std::vector<Polygon> wholeFaces(const std::vector<Corners> &triangles) {
  using Order = std::array<size_t, 3>;
  using Plane = std::tuple<Order, Key, int64_t>;
  std::map<Plane, size_t> known;
  std::vector<std::pair<Order, std::vector<Polygon>>> planes;
  for (const Corners &triangle : triangles) {
    std::array<Key, 3> at{};
    for (size_t i = 0; i < 3; ++i) {
      for (size_t axis = 0; axis < 3; ++axis) {
        at[i][axis] = static_cast<int64_t>(roundEven(triangle[i][axis]));
      }
    }
    Key u{};
    Key v{};
    for (size_t axis = 0; axis < 3; ++axis) {
      u[axis] = at[1][axis] - at[0][axis];
      v[axis] = at[2][axis] - at[0][axis];
    }
    Key normal{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const int64_t scale = std::gcd(std::gcd(normal[0], normal[1]), normal[2]);
    if (scale == 0) {
      continue;
    }
    int64_t distance = 0;
    for (size_t axis = 0; axis < 3; ++axis) {
      normal[axis] /= scale;
      distance += normal[axis] * at[0][axis];
    }
    // Seen along the axis the plane faces most, so that it keeps its shape.
    const Key faces{std::abs(normal[0]), std::abs(normal[1]), std::abs(normal[2])};
    const Order order = faces[1] >= std::max(faces[0], faces[2]) ? Order{0, 1, 2}
                        : faces[0] >= faces[2]                   ? Order{2, 0, 1}
                                                                 : Order{0, 2, 1};
    const auto [place, first] = known.try_emplace({order, normal, distance}, planes.size());
    if (first) {
      planes.push_back({order, {}});
    }
    Polygon seen;
    for (const Key &corner : at) {
      seen.push_back({static_cast<double>(corner[order[0]]), static_cast<double>(corner[order[1]]),
                      static_cast<double>(corner[order[2]])});
    }
    planes[place->second].second.push_back(std::move(seen));
  }
  std::vector<Polygon> out;
  for (const auto &[order, members] : planes) {
    for (const Joined &whole : joined(members, [](size_t, size_t) {
           return true;
         })) {
      const Polygon &polygon = whole.outline;
      Polygon kept;
      for (size_t i = 0; i < polygon.size(); ++i) {
        const Vec3 &a = polygon[(i + polygon.size() - 1) % polygon.size()];
        const Vec3 &b = polygon[i];
        const Vec3 &c = polygon[(i + 1) % polygon.size()];
        // A corner on a straight edge is where a piece ended.
        if (cross(sub(b, a), sub(c, b)) != Vec3{}) {
          Vec3 &corner = kept.emplace_back();
          for (size_t axis = 0; axis < 3; ++axis) {
            corner[order[axis]] = b[axis];
          }
        }
      }
      out.push_back(std::move(kept));
    }
  }
  return out;
}

// The drawn ramps joined where they go on in one plane and paint.
std::vector<Placed> joinedRamps(const std::vector<Ramp> &drawn) {
  std::vector<Polygon> outlines;
  outlines.reserve(drawn.size());
  for (const Ramp &ramp : drawn) {
    outlines.emplace_back(ramp.positions.begin(), ramp.positions.end());
  }
  std::vector<Placed> out;
  for (Joined &whole : joined(outlines, [&](size_t i, size_t j) {
         return drawn[i].continues(drawn[j]);
       })) {
    Ramp ramp = drawn[whole.members[0]];
    ramp.outline = std::move(whole.outline);
    out.push_back({boxOf(ramp.outline), std::move(ramp)});
  }
  return out;
}

} // namespace

std::optional<Bytes> steppedCollision(const zsi::Scene &scene, const std::vector<Ramp> &drawn,
                                      const Style &style) {
  const std::vector<Placed> placed = joinedRamps(drawn);
  Making making(scene);
  std::vector<size_t> slopes;
  std::vector<size_t> others;
  for (size_t i = 0; i < scene.polygons.size(); ++i) {
    const int up = scene.polygons[i].normal[1];
    const double slope = static_cast<double>(std::abs(up)) / zsi::kNormalOne;
    if (up > 0 && std::cos(kMostSlope) <= slope && slope <= std::cos(kLeastSlope)) {
      slopes.push_back(i);
    } else if (up > 0 && slope > std::cos(kMostSlope)) {
      making.keep(i);
    } else {
      others.push_back(i);
    }
  }
  std::vector<Polygon> sloped;
  sloped.reserve(slopes.size());
  for (const size_t source : slopes) {
    sloped.push_back(cornersOf(scene, source));
  }
  const auto sameSurface = [&](size_t i, size_t j) {
    const zsi::Polygon &a = scene.polygons[slopes[i]];
    const zsi::Polygon &b = scene.polygons[slopes[j]];
    for (size_t corner = 0; corner < 3; ++corner) {
      if (((uint32_t{a.corners[corner]} ^ b.corners[corner]) & ~uint32_t{zsi::kVertexIndex}) != 0) {
        return false;
      }
    }
    return a.surface == b.surface && a.normal == b.normal && a.distance == b.distance &&
           a.word == b.word;
  };
  std::vector<Footing> footings;
  for (const Joined &whole : joined(sloped, sameSurface)) {
    const size_t source = slopes[whole.members[0]];
    auto [on, rest] = overRamps(whole.outline, placed);
    if (on.empty()) {
      for (const size_t member : whole.members) {
        making.keep(slopes[member]);
      }
      continue;
    }
    for (const Polygon &piece : rest) {
      making.addAll(piece, source, false);
    }
    for (auto &[over, ramp] : on) {
      footings.push_back({source, std::move(over), ramp});
    }
  }
  if (footings.empty()) {
    return std::nullopt;
  }
  std::vector<const Placed *> clearing;
  for (const Footing &footing : footings) {
    const auto found = std::ranges::find(placed, footing.ramp, [](const Placed &each) {
      return &each.ramp;
    });
    if (style.clearsUnder(*footing.ramp) &&
        std::ranges::find(clearing, &*found) == clearing.end()) {
      clearing.push_back(&*found);
    }
  }
  for (const size_t source : others) {
    const auto cleared = clearOfSteps(cornersOf(scene, source), clearing);
    if (!cleared) {
      making.keep(source);
      continue;
    }
    for (const Polygon &piece : *cleared) {
      making.addAll(piece, source, false);
    }
  }
  std::vector<std::pair<size_t, std::vector<Corners>>> treads;
  std::map<size_t, size_t> known;
  for (const Tread &tread : style.floor(footings, drawn)) {
    const auto [place, first] = known.try_emplace(tread.source, treads.size());
    if (first) {
      treads.push_back({tread.source, {}});
    }
    treads[place->second].second.push_back(tread.corners);
  }
  for (const auto &[source, triangles] : treads) {
    for (const Polygon &polygon : wholeFaces(triangles)) {
      making.addAll(polygon, source, true);
    }
  }
  return making.made();
}

} // namespace z3d::setup::stairs
