#include "vegetation/growth.hpp"

#include "base/python_random.hpp"
#include "vegetation/leaves.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <numeric>
#include <optional>
#include <unordered_map>

namespace z3d::setup::vegetation {
namespace {

// A range of steps, both ends in.
struct Steps {
  int fewest;
  int most;
};

// World units a stem grows a step.
constexpr double kStep = kStemStep;
// Card area (square world units) to a seed.
constexpr double kSeedArea = 1400.0;
constexpr Steps kMainSteps{30, 90};
constexpr Steps kBranchSteps{10, 40};
// A stem's chance a step to branch, by how deep a branch it is; branches go no deeper.
constexpr std::array kBranching{0.05, 0.02, 0.0};
// How much a step keeps its heading, leans up (by the branch's depth), and wanders.
constexpr double kKeep = 0.8;
constexpr std::array kClimb{0.35, 0.12, 0.05};
constexpr double kWander = 0.45;
// The share of the seeds whose stem trails down, so the cards' feet are covered too.
constexpr double kTrailDown = 0.3;
// A stem that runs off an edge while climbing hangs from it with this chance.
constexpr double kHangChance = 0.55;
constexpr Steps kHangSteps{4, 16};
// Otherwise it runs on past the edge in the card's plane with this chance.
constexpr double kOverrunChance = 0.5;
constexpr Steps kOverrunSteps{1, 3};
// A step that lands farther than this share of a step from the card has left it.
constexpr double kOffCard = 0.5;
// The card is then covered: wherever no stem passes within kCoverReach (world units, about a leaf's
// reach) of a point sampled every kCoverSpacing over it, a stem is seeded there, until no more than
// kCoverBare of the points are bare.
constexpr double kCoverReach = 5.5;
constexpr double kCoverSpacing = 3.0;
constexpr double kCoverBare = 0.02;
// The grid's cell for finding a card's faces near a point, in world units.
constexpr double kFindCell = 24.0;
constexpr Vec3 kUp{0.0, 1.0, 0.0};
constexpr double kDegree = std::numbers::pi / 180.0;

int drawn(PythonRandom &pick, Steps steps) {
  return pick.between(steps.fewest, steps.most);
}

// Numbers by the cell of a grid their places are in.
using Cell = std::array<int64_t, 3>;

struct CellHash {
  size_t operator()(const Cell &cell) const {
    uint64_t hash = 0;
    for (const int64_t part : cell) {
      hash = (hash ^ static_cast<uint64_t>(part)) * 0x9E3779B97F4A7C15U;
      hash ^= hash >> 32U;
    }
    return hash;
  }
};

template <typename Value> using Cells = std::unordered_map<Cell, std::vector<Value>, CellHash>;

Cell cellOf(const Vec3 &point, double side) {
  Cell cell{};
  for (size_t axis = 0; axis < 3; ++axis) {
    cell[axis] = static_cast<int64_t>(std::floor(point[axis] / side));
  }
  return cell;
}

// The cells from `low` to `high`, both inside.
struct CellBox {
  Cell low{};
  Cell high{};
};

// Calls visit(value) for what the box's cells hold, until it returns true.
template <typename Value, typename Visit>
bool anyIn(const Cells<Value> &cells, const CellBox &box, const Visit &visit) {
  const auto &[low, high] = box;
  for (int64_t x = low[0]; x <= high[0]; ++x) {
    for (int64_t y = low[1]; y <= high[1]; ++y) {
      for (int64_t z = low[2]; z <= high[2]; ++z) {
        const auto found = cells.find({x, y, z});
        if (found != cells.end() && std::ranges::any_of(found->second, visit)) {
          return true;
        }
      }
    }
  }
  return false;
}

template <typename Value, typename Visit>
bool anyAround(const Cells<Value> &cells, const Cell &cell, const Visit &visit) {
  return anyIn(
      cells,
      CellBox{{cell[0] - 1, cell[1] - 1, cell[2] - 1}, {cell[0] + 1, cell[1] + 1, cell[2] + 1}},
      visit);
}

// A place on a triangle, and its share of each corner.
struct OnTriangle {
  Vec3 point{};
  Vec3 weights{};
};

// The point of triangle abc nearest p (Ericson, Real-Time Collision Detection 5.1.5).
OnTriangle closest(const Vec3 &p, const Vec3 &a, const Vec3 &b, const Vec3 &c) {
  const Vec3 ab = sub(b, a);
  const Vec3 ac = sub(c, a);
  const Vec3 ap = sub(p, a);
  const double d1 = dot(ab, ap);
  const double d2 = dot(ac, ap);
  if (d1 <= 0 && d2 <= 0) {
    return {a, {1.0, 0.0, 0.0}};
  }
  const Vec3 bp = sub(p, b);
  const double d3 = dot(ab, bp);
  const double d4 = dot(ac, bp);
  if (d3 >= 0 && d4 <= d3) {
    return {b, {0.0, 1.0, 0.0}};
  }
  const double vc = d1 * d4 - d3 * d2;
  if (vc <= 0 && d1 >= 0 && d3 <= 0) {
    const double v = d1 / (d1 - d3);
    return {add(a, scale(ab, v)), {1 - v, v, 0.0}};
  }
  const Vec3 cp = sub(p, c);
  const double d5 = dot(ab, cp);
  const double d6 = dot(ac, cp);
  if (d6 >= 0 && d5 <= d6) {
    return {c, {0.0, 0.0, 1.0}};
  }
  const double vb = d5 * d2 - d1 * d6;
  if (vb <= 0 && d2 >= 0 && d6 <= 0) {
    const double w = d2 / (d2 - d6);
    return {add(a, scale(ac, w)), {1 - w, 0.0, w}};
  }
  const double va = d3 * d6 - d5 * d4;
  if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
    const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
    return {add(b, scale(sub(c, b), w)), {0.0, 1 - w, w}};
  }
  const double denominator = 1.0 / (va + vb + vc);
  const double v = vb * denominator;
  const double w = vc * denominator;
  return {add(a, add(scale(ab, v), scale(ac, w))), {1 - v - w, v, w}};
}

Vec3 blended(const std::array<Vec3, 3> &values, const Vec3 &weights) {
  Vec3 out{};
  for (size_t part = 0; part < 3; ++part) {
    out[part] = sum(
        {weights[0] * values[0][part], weights[1] * values[1][part], weights[2] * values[2][part]});
  }
  return out;
}

// A card's faces, found by a grid.
class Surface {
public:
  explicit Surface(std::span<const Face> faces) : faces_(faces) {
    constexpr double kReach = kStep * 2;
    for (size_t number = 0; number < faces.size(); ++number) {
      const auto &[a, b, c] = faces[number].corners;
      Vec3 low{};
      Vec3 high{};
      for (size_t axis = 0; axis < 3; ++axis) {
        low[axis] = std::min({a[axis], b[axis], c[axis]}) - kReach;
        high[axis] = std::max({a[axis], b[axis], c[axis]}) + kReach;
      }
      const Cell first = cellOf(low, kFindCell);
      const Cell last = cellOf(high, kFindCell);
      for (int64_t x = first[0]; x <= last[0]; ++x) {
        for (int64_t y = first[1]; y <= last[1]; ++y) {
          for (int64_t z = first[2]; z <= last[2]; ++z) {
            cells_[{x, y, z}].push_back(number);
          }
        }
      }
    }
  }

  [[nodiscard]] std::span<const Face> faces() const {
    return faces_;
  }

  // The card's point nearest `p` within a cell's reach, as a stem's.
  [[nodiscard]] std::optional<StemPoint> nearest(const Vec3 &p) const {
    const auto cell = cells_.find(cellOf(p, kFindCell));
    if (cell == cells_.end()) {
      return std::nullopt;
    }
    double best = std::numeric_limits<double>::infinity();
    OnTriangle found;
    size_t face = 0;
    for (const size_t number : cell->second) {
      const auto &[a, b, c] = faces_[number].corners;
      const OnTriangle place = closest(p, a, b, c);
      const Vec3 off = sub(p, place.point);
      const double distance = dot(off, off);
      if (distance < best) {
        best = distance;
        found = place;
        face = number;
      }
    }
    return at(face, found);
  }

  [[nodiscard]] StemPoint at(size_t face, const OnTriangle &place) const {
    return {place.point, faces_[face].normal, blended(faces_[face].colors, place.weights), 0.0};
  }

private:
  std::span<const Face> faces_;
  Cells<size_t> cells_;
};

// `v`, across `normal`, turned by `angle` about it.
Vec3 turned(const Vec3 &v, const Vec3 &normal, double angle) {
  const Vec3 other = cross(normal, v);
  return add(scale(v, std::cos(angle)), scale(other, std::sin(angle)));
}

// A place spread evenly over `face`.
OnTriangle sampled(const Face &face, PythonRandom &pick) {
  double b = pick.random();
  double c = pick.random();
  if (b + c > 1) {
    b = 1 - b;
    c = 1 - c;
  }
  const Vec3 weights{1 - b - c, b, c};
  return {blended(face.corners, weights), weights};
}

class Grower {
public:
  Grower(const Surface &surface, PythonRandom &pick) : surface_(surface), pick_(pick) {
  }

  [[nodiscard]] const std::vector<Stem> &stems() const {
    return stems_;
  }

  void grow(const StemPoint &start, size_t depth, Vec3 heading, int steps) {
    Stem stem{start};
    StemPoint node = start;
    for (int step = 0; step < steps; ++step) {
      const Vec3 up = tangent(kUp, node.normal).value_or(Vec3{});
      const Vec3 leaning = add(scale(heading, kKeep), scale(up, kClimb[depth]));
      Vec3 want = add(leaning, scale(anyTangent(node.normal), kWander));
      want = tangent(want, node.normal).value_or(heading);
      const Vec3 target = add(node.point, scale(want, kStep));
      const auto found = surface_.nearest(target);
      if (!found || length(sub(found->point, target)) > kOffCard * kStep) {
        if (want[1] > 0.3 && pick_.random() < kHangChance) {
          hang(stem, node, want);
        } else if (pick_.random() < kOverrunChance) {
          overrun(stem, node, want);
        }
        break;
      }
      const Vec3 moved = sub(found->point, node.point);
      heading = tangent(moved, found->normal).value_or(tangent(want, found->normal).value_or(want));
      node = *found;
      stem.push_back(node);
      if (depth + 1 < kBranching.size() && step > 2 && pick_.random() < kBranching[depth]) {
        const double way = eitherSide(pick_);
        const double side = way * pick_.uniform(45 * kDegree, 95 * kDegree);
        const Vec3 away = turned(heading, node.normal, side);
        grow(node, depth + 1, away, drawn(pick_, kBranchSteps));
      }
    }
    if (stem.size() > 1) {
      stems_.push_back(std::move(stem));
    }
  }

private:
  Vec3 anyTangent(const Vec3 &normal) {
    while (true) {
      const Vec3 v{pick_.uniform(-1, 1), pick_.uniform(-1, 1), pick_.uniform(-1, 1)};
      const double size = dot(v, v);
      if (0.05 < size && size <= 1) {
        if (const auto found = tangent(v, normal)) {
          return *found;
        }
      }
    }
  }

  // A few steps on past the card's edge, in its plane, so the edge is ragged.
  void overrun(Stem &stem, const StemPoint &from, Vec3 heading) {
    StemPoint node = from;
    node.hang = 0.0;
    const int count = drawn(pick_, kOverrunSteps);
    for (int step = 0; step < count; ++step) {
      heading = tangent(add(heading, scale(anyTangent(node.normal), kWander)), node.normal)
                    .value_or(heading);
      node.point = add(node.point, scale(heading, kStep));
      stem.push_back(node);
    }
  }

  // Over the edge and down, swinging freer the longer it hangs.
  void hang(Stem &stem, const StemPoint &from, const Vec3 &heading) {
    StemPoint node = from;
    const int count = drawn(pick_, kHangSteps);
    Vec3 way = unit(add(scale(heading, 0.5), node.normal));
    for (int step = 0; step < count; ++step) {
      const Vec3 sway{pick_.uniform(-0.2, 0.2), -0.6, pick_.uniform(-0.2, 0.2)};
      way = unit(add(scale(way, 0.7), sway));
      node.point = add(node.point, scale(way, kStep));
      node.hang = static_cast<double>(step + 1) / count;
      stem.push_back(node);
    }
  }

  const Surface &surface_;
  PythonRandom &pick_;
  std::vector<Stem> stems_;
};

// Stems seeded where the card is still bare.
void cover(Grower &grower, const Surface &surface, PythonRandom &pick) {
  struct Sample {
    size_t face;
    OnTriangle place;
  };
  std::vector<Sample> samples;
  for (size_t face = 0; face < surface.faces().size(); ++face) {
    const double wanted = roundEven(area(surface.faces()[face]) / (kCoverSpacing * kCoverSpacing));
    const int count = std::max(1, static_cast<int>(wanted));
    for (int sample = 0; sample < count; ++sample) {
      samples.push_back({face, sampled(surface.faces()[face], pick)});
    }
  }
  // A sample is covered when a stem's point lies within kCoverReach of it; a cell is that wide, so
  // only its own and the neighbouring cells' can.
  const auto covers = [](const Vec3 &a, const Vec3 &b) {
    return length(sub(a, b)) <= kCoverReach;
  };
  Cells<Vec3> near;
  for (const Stem &stem : grower.stems()) {
    for (const StemPoint &node : stem) {
      near[cellOf(node.point, kCoverReach)].push_back(node.point);
    }
  }
  std::vector<Sample> first;
  for (const Sample &sample : samples) {
    const Vec3 &point = sample.place.point;
    if (!anyAround(near, cellOf(point, kCoverReach), [&](const Vec3 &other) {
          return covers(other, point);
        })) {
      first.push_back(sample);
    }
  }
  Cells<size_t> waiting;
  for (size_t index = 0; index < first.size(); ++index) {
    waiting[cellOf(first[index].place.point, kCoverReach)].push_back(index);
  }
  std::vector<bool> gone(first.size());
  std::vector<size_t> bare(first.size());
  std::iota(bare.begin(), bare.end(), size_t{0});
  size_t counted = grower.stems().size();
  while (static_cast<double>(bare.size()) > kCoverBare * static_cast<double>(samples.size())) {
    const size_t index = bare[pick.below(bare.size())];
    // Its seed may grow nothing (an edge its stem leaves at once): it counts as covered all the
    // same.
    gone[index] = true;
    const StemPoint start = surface.at(first[index].face, first[index].place);
    const Vec3 up = tangent(kUp, start.normal).value_or(Vec3{1.0, 0.0, 0.0});
    const double turn = pick.uniform(-std::numbers::pi, std::numbers::pi);
    grower.grow(start, 0, turned(up, start.normal, turn), drawn(pick, kBranchSteps));
    for (; counted < grower.stems().size(); ++counted) {
      for (const StemPoint &node : grower.stems()[counted]) {
        anyAround(waiting, cellOf(node.point, kCoverReach), [&](size_t other) {
          if (!gone[other] && covers(node.point, first[other].place.point)) {
            gone[other] = true;
          }
          return false;
        });
      }
    }
    std::erase_if(bare, [&](size_t other) {
      return gone[other];
    });
  }
}

} // namespace

double area(const Face &face) {
  const auto &[a, b, c] = face.corners;
  return length(cross(sub(b, a), sub(c, a))) / 2;
}

std::vector<Instance> grownIvy(std::span<const Face> faces, std::string_view seed) {
  const Surface surface(faces);
  PythonRandom pick(seed);
  Grower grower(surface, pick);
  Sum total;
  std::vector<double> sums;
  for (const Face &face : faces) {
    total.add(area(face));
    sums.push_back((sums.empty() ? 0.0 : sums.back()) + area(face));
  }
  std::vector<size_t> seeds(static_cast<size_t>(roundEven(total.value() / kSeedArea)));
  for (size_t &face : seeds) {
    face = pick.weighted(sums);
  }
  for (const size_t face : seeds) {
    const StemPoint start = surface.at(face, sampled(faces[face], pick));
    const Vec3 up = tangent(kUp, start.normal).value_or(Vec3{1.0, 0.0, 0.0});
    const double lean = pick.uniform(-0.6, 0.6);
    const double turn = lean + (pick.random() < kTrailDown ? std::numbers::pi : 0.0);
    grower.grow(start, 0, turned(up, start.normal, turn), drawn(pick, kMainSteps));
  }
  cover(grower, surface, pick);
  return leavedIvy(grower.stems(), pick);
}

} // namespace z3d::setup::vegetation
