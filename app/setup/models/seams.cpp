#include "models/seams.hpp"

#include "models/cmb.hpp"
#include "models/zsi.hpp"

#include <mm3d/town_plan.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace z3d::setup::seams {
namespace {

namespace town = z3dmods::mm3d::town;

// A line in a model's own coordinates: across `axis`, for what has its middle between two places
// along the other.
struct Line {
  size_t axis;
  double at;
  double low;
  double high;
};

// Nearer than this a corner is on the line; the patch's own slack is twice that.
constexpr double kOnLine = 0.5;
// Corners this near are one place.
constexpr double kTouching = 0.05;

// Two sections' steps need not meet at one height. A floor's edge on the line goes on this far
// down, past the highest step, and leans this far in under it, which keeps it with its own side
// where the patch cuts (model_cut.cpp).
constexpr double kEdgeDown = 12.0;
constexpr double kEdgeIn = 2.0;
constexpr double kFloorUp = 0.8;
// Nor need their walls and ceilings stand in one place: North's way to South is 0.4 wider on each
// side than South's. Their edges go on this far behind their faces.
constexpr double kEdgeBehind = 3.0;
// The two sides' edges lean apart, and a straight look at the line would go between them. Behind,
// each goes on to this far past the line, this much deeper. The patch's slack is 1.
constexpr double kEdgeOver = 0.8;
constexpr double kEdgeDeeper = 1.2;
// A place on an edge: how deep, as a share of it, and how far in from the line.
struct Lean {
  double deep;
  double in;
};
// A floor's edge reaches this far aside under them, for the corner where the other floor is lower.
constexpr double kEdgeAside = 1.0;

// A wall that goes on from its end to the line, and there across to where the next section's wall
// stands. On the plan, as the passages are.
struct Return {
  size_t section;
  double x;    // the end of the wall
  double line; // the picture's
  double z;    // where the wall stands
  double to;   // where the other stands
};

// South's way to the Laundry Pool is 115 wide and the pool's mouth 80, and neither model has a wall
// across the rest: the game fades out before it could be seen (docs/plans/0176-area-changes.md).
constexpr std::array kReturns{Return{.section = 4, .x = -1200, .line = -1199, .z = 720, .to = 758}};
static_assert(town::sameSection(0xDA00, (town::kFirstSection + 4) << town::kSectionShift));

// Beams that stand out from a wall and are cut at the line, where one could look into them from
// across it: each gets an end, from its face back to the wall.
struct End {
  size_t section;
  double line; // the picture's, with the beams on its low side
  double low;  // where their faces stand
  double high;
  double to; // the wall
};
constexpr std::array kEnds{End{.section = 4, .line = -1199, .low = 640.5, .high = 648, .to = 640}};

// A block seen from above only since the passage to it stays open, of which the game has the
// walls: a top, of the floor that lies at `like`.
struct Top {
  size_t section;
  double height;
  std::array<double, 2> like;
  std::array<std::array<double, 2>, 4> corners; // round it as one sees them from above
};
// The quay by the Laundry Pool, up to the houses behind it.
constexpr std::array kTops{
    Top{.section = 4,
        .height = 120,
        .like = {-1518, 663},
        .corners = {{{-1733, 626}, {-1733, 1160}, {-1511, 1160}, {-1511, 720}}}}};

// Plates that end at `from`, where the wall behind goes on overgrown in another picture: they go
// on over that stretch, level at the top, as far down as the ground. On the plan.
struct Plates {
  size_t section;
  double line; // the wall's
  double top;
  double from;
  // The ground along the wall, its first place the end of the plates there are.
  std::array<std::array<double, 2>, 4> ground;
  // The plates' stretch of their picture, and how wide that stands.
  double picture;
  double width;
  // Where that stretch has the foot of its grass. The end of the old plates has more grass in the
  // picture, and its foot higher.
  double foot;
};
// By North's gate, on the side where the ground rises (docs/issues/0208).
constexpr std::array kPlates{
    Plates{.section = 2,
           .line = -3066.1,
           .top = 250,
           .from = -128.7,
           .ground = {{{-128.6, 212.1}, {-60.1, 225.3}, {79.4, 238.5}, {117.5, 240}}},
           .picture = 0.5,
           .width = 141,
           .foot = 0.8164}};
static_assert(town::sameSection(0xD620, (town::kFirstSection + 2) << town::kSectionShift));
// How far the new plates go into the ground, which their lower edge need not meet point for point.
constexpr double kSunk = 1.0;

struct Additions {
  std::vector<Return> returns;
  std::vector<Plates> plates;
  std::vector<End> ends;
  std::vector<Top> tops;
};

// A shape's triangles as they are split, and the vertices that adds.
class Split {
public:
  Split(const cmb::Model &model, const cmb::Shape &shape)
      : added_(cmb::columnsFor(model.arrays(shape))), triangles_(model.triangles(shape)),
        first_(static_cast<uint32_t>(model.endOf(shape))) {
    for (const auto &[slice, column] : added_) {
      own_.emplace(slice, model.column(shape, slice));
    }
  }

  void along(const Line &line) {
    made_.clear();
    std::vector<cmb::Triangle> out;
    out.reserve(triangles_.size());
    for (const cmb::Triangle &triangle : triangles_) {
      if (crosses(triangle, line)) {
        cut(triangle, line, out);
        changed_ = true;
      } else {
        out.push_back(triangle);
      }
    }
    triangles_ = std::move(out);
  }

  // Each edge of a triangle that stands at the end of the wall gets a piece of the same wall
  // across.
  void turn(const Return &corner) {
    const auto atEnd = [&](uint32_t vertex) {
      return std::abs(place(vertex, 0) - corner.x) <= kOnLine &&
             std::abs(place(vertex, 2) - corner.z) <= kOnLine;
    };
    const auto wall = triangles_;
    for (const cmb::Triangle &triangle : wall) {
      for (size_t i = 0; i < triangle.size(); ++i) {
        const uint32_t from = triangle[i];
        const uint32_t to = triangle[(i + 1) % triangle.size()];
        const uint32_t inner = triangle[(i + 2) % triangle.size()];
        if (!atEnd(from) || !atEnd(to) || std::abs(place(inner, 2) - corner.z) > kOnLine) {
          continue;
        }
        const Edge edge{.from = from, .to = to, .inner = inner};
        const double along = corner.line - corner.x;
        const double across = corner.to - corner.z;
        addPiece({from, to}, {further(edge, from, {along, 0.0}, false),
                              further(edge, to, {along, 0.0}, false)});
        addPiece(
            {further(edge, from, {along, 0.0}, true), further(edge, to, {along, 0.0}, true)},
            {further(edge, from, {along, across}, true), further(edge, to, {along, across}, true)});
        changed_ = true;
      }
    }
  }

  void close(const End &end) {
    const auto onFace = [&](uint32_t vertex) {
      return place(vertex, 2) >= end.low && place(vertex, 2) <= end.high;
    };
    const auto atEnd = [&](uint32_t vertex) {
      return std::abs(place(vertex, 0) - end.line) <= kTouching && onFace(vertex);
    };
    const auto beams = triangles_;
    for (const cmb::Triangle &triangle : beams) {
      for (size_t i = 0; i < triangle.size(); ++i) {
        const Edge edge{.from = triangle[i],
                        .to = triangle[(i + 1) % triangle.size()],
                        .inner = triangle[(i + 2) % triangle.size()]};
        if (!atEnd(edge.from) || !atEnd(edge.to) || !onFace(edge.inner) ||
            place(edge.inner, 0) > end.line - kTouching ||
            std::abs(place(edge.to, 1) - place(edge.from, 1)) < kTouching) {
          continue;
        }
        const auto back = [&](uint32_t vertex) {
          return further(edge, vertex, {0.0, end.to - place(vertex, 2)}, true);
        };
        addPiece(
            {further(edge, edge.from, {0.0, 0.0}, true), further(edge, edge.to, {0.0, 0.0}, true)},
            {back(edge.from), back(edge.to)});
        changed_ = true;
      }
    }
  }

  void cover(const Top &top) {
    for (const cmb::Triangle &triangle : std::vector(triangles_)) {
      if (facing(triangle)[1] <= kFloorUp || !holds(triangle, top.like)) {
        continue;
      }
      std::array<uint32_t, 4> made{};
      for (size_t i = 0; i < made.size(); ++i) {
        made.at(i) = onward(triangle, top.corners.at(i), top.height);
      }
      triangles_.push_back({made[0], made[1], made[2]});
      triangles_.push_back({made[0], made[2], made[3]});
      changed_ = true;
      return;
    }
  }

  // The plates' own shape gets the rest of them; another loses what stood there.
  void plate(const Plates &plates) {
    const double end = plates.ground.back()[0];
    std::optional<uint32_t> above;
    std::optional<uint32_t> below;
    for (const cmb::Triangle &triangle : triangles_) {
      if (!std::ranges::all_of(triangle, [&](uint32_t vertex) {
            return std::abs(place(vertex, 2) - plates.line) <= kOnLine &&
                   place(vertex, 0) <= plates.from + kOnLine;
          })) {
        continue;
      }
      for (const uint32_t vertex : triangle) {
        if (std::abs(place(vertex, 0) - plates.from) > kOnLine) {
          continue;
        }
        if (std::abs(place(vertex, 1) - plates.top) <= kOnLine) {
          above = vertex;
        } else if (std::abs(place(vertex, 1) - plates.ground.front()[1]) <= kOnLine) {
          below = vertex;
        }
      }
    }
    if (above && below) {
      extend(plates, *above, *below);
      changed_ = true;
      return;
    }
    const size_t gone = std::erase_if(triangles_, [&](const cmb::Triangle &triangle) {
      return std::ranges::all_of(triangle, [&](uint32_t vertex) {
        return std::abs(place(vertex, 2) - plates.line) <= kOnLine &&
               place(vertex, 0) >= plates.from - kOnLine && place(vertex, 0) <= end + kOnLine &&
               place(vertex, 1) <= plates.top + kOnLine;
      });
    });
    changed_ = changed_ || gone != 0;
  }

  [[nodiscard]] bool changed() const {
    return changed_;
  }
  [[nodiscard]] const cmb::Columns &added() const {
    return added_;
  }
  [[nodiscard]] cmb::Indices indices() const {
    cmb::Indices out;
    for (const cmb::Triangle &triangle : triangles_) {
      out.insert(out.end(), triangle.begin(), triangle.end());
    }
    return out;
  }

private:
  // A triangle's upright edge, and its third corner.
  struct Edge {
    uint32_t from;
    uint32_t to;
    uint32_t inner;
  };

  // How far along a wall, and then across.
  struct Way {
    double along;
    double across;
  };

  // A place along a wall and its height, and the place in the wall's picture.
  struct Spot {
    std::array<double, 2> wall;
    std::array<double, 2> picture;
  };

  // A vertex again, at another place along its wall and in its picture.
  uint32_t placed(uint32_t vertex, const Spot &spot) {
    const auto number = first_ + static_cast<uint32_t>(added_.at(cmb::Slice::Position).size());
    for (auto &[slice, column] : added_) {
      const auto old = value(slice, vertex);
      std::vector<double> made(old.begin(), old.end());
      if (slice == cmb::Slice::Position) {
        made[0] = spot.wall[0];
        made[1] = spot.wall[1];
      } else if (slice == cmb::Slice::Tex0) {
        made = {spot.picture[0], spot.picture[1]};
      }
      column.push(made);
    }
    return number;
  }

  // The plates from the two corners they end in, cut where the ground bends and where their
  // stretch of the picture starts again: nothing beside it in the picture is theirs.
  void extend(const Plates &plates, uint32_t above, uint32_t below) {
    const double end = plates.ground.back()[0];
    double x = plates.from;
    double at = std::fmod(value(cmb::Slice::Tex0, above)[0], plates.picture);
    double ground = plates.ground.front()[1];
    const double high = value(cmb::Slice::Tex0, above)[1];
    size_t next = 1;
    while (x < end) {
      const double rest = (plates.picture - at) / plates.picture * plates.width;
      const auto &bend = plates.ground.at(next);
      const double to = std::min(x + rest, bend[0]);
      const double slope = (bend[1] - ground) / (bend[0] - x);
      const double there = ground + slope * (to - x);
      const double reached = at + (to - x) / plates.width * plates.picture;
      const uint32_t lowFrom =
          placed(below, {.wall = {x, ground - kSunk}, .picture = {at, plates.foot}});
      const uint32_t lowTo =
          placed(below, {.wall = {to, there - kSunk}, .picture = {reached, plates.foot}});
      const uint32_t highFrom = placed(above, {.wall = {x, plates.top}, .picture = {at, high}});
      const uint32_t highTo = placed(above, {.wall = {to, plates.top}, .picture = {reached, high}});
      triangles_.push_back({highFrom, lowFrom, lowTo});
      triangles_.push_back({highFrom, lowTo, highTo});
      at = to == bend[0] ? reached : 0.0;
      next += to == bend[0] ? 1 : 0;
      ground = there;
      x = to;
    }
  }

  // What lies between an edge, as its triangle goes round it, and the same edge further on.
  void addPiece(const std::array<uint32_t, 2> &edge, const std::array<uint32_t, 2> &next) {
    triangles_.push_back({edge[1], edge[0], next[0]});
    triangles_.push_back({edge[1], next[0], next[1]});
  }

  // A vertex of the edge again, this far along the wall and then across, its pictures going on as
  // they come along the wall. Round the corner it faces along x.
  uint32_t further(const Edge &edge, uint32_t vertex, const Way &way, bool round) {
    const auto [along, across] = way;
    const auto number = first_ + static_cast<uint32_t>(added_.at(cmb::Slice::Position).size());
    const double out = place(edge.from, 0) - place(edge.inner, 0);
    const double share =
        (place(edge.inner, 1) - place(edge.from, 1)) / (place(edge.to, 1) - place(edge.from, 1));
    for (auto &[slice, column] : added_) {
      const auto old = value(slice, vertex);
      std::vector<double> made(old.begin(), old.end());
      if (slice == cmb::Slice::Position) {
        made[0] += along;
        made[2] += across;
      } else if (slice == cmb::Slice::Normal && round) {
        made = {std::copysign(1.0, out), 0.0, 0.0};
      } else if (slice == cmb::Slice::Tex0 || slice == cmb::Slice::Tex1 ||
                 slice == cmb::Slice::Tex2) {
        const auto start = value(slice, edge.from);
        const auto end = value(slice, edge.to);
        const auto inner = value(slice, edge.inner);
        for (size_t i = 0; i < made.size(); ++i) {
          const double beside = start[i] + (end[i] - start[i]) * share;
          made[i] += (beside - inner[i]) / std::abs(out) * (std::abs(along) + std::abs(across));
        }
      }
      column.push(made);
    }
    return number;
  }

  // How much of each corner makes up a spot on the plan.
  [[nodiscard]] std::array<double, 3> shares(const cmb::Triangle &triangle,
                                             const std::array<double, 2> &spot) const {
    const auto area = [&](const std::array<double, 2> &a, const std::array<double, 2> &b) {
      return (a[0] - spot[0]) * (b[1] - spot[1]) - (a[1] - spot[1]) * (b[0] - spot[0]);
    };
    std::array<std::array<double, 2>, 3> plan{};
    for (size_t i = 0; i < plan.size(); ++i) {
      plan.at(i) = {place(triangle.at(i), 0), place(triangle.at(i), 2)};
    }
    std::array<double, 3> out{area(plan[1], plan[2]), area(plan[2], plan[0]),
                              area(plan[0], plan[1])};
    const double all = out[0] + out[1] + out[2];
    for (double &share : out) {
      share /= all;
    }
    return out;
  }

  [[nodiscard]] bool holds(const cmb::Triangle &triangle, const std::array<double, 2> &spot) const {
    return std::ranges::all_of(shares(triangle, spot), [](double share) {
      return share >= 0.0;
    });
  }

  // A level vertex whose pictures go on from the triangle's, in the colours of its middle.
  uint32_t onward(const cmb::Triangle &triangle, const std::array<double, 2> &spot, double height) {
    const auto number = first_ + static_cast<uint32_t>(added_.at(cmb::Slice::Position).size());
    const auto share = shares(triangle, spot);
    for (auto &[slice, column] : added_) {
      const bool picture =
          slice == cmb::Slice::Tex0 || slice == cmb::Slice::Tex1 || slice == cmb::Slice::Tex2;
      std::vector<double> made(column.width());
      for (size_t i = 0; i < made.size(); ++i) {
        for (size_t corner = 0; corner < triangle.size(); ++corner) {
          made[i] +=
              value(slice, triangle.at(corner))[i] * (picture ? share.at(corner) : 1.0 / 3.0);
        }
      }
      if (slice == cmb::Slice::Position) {
        made = {spot[0], height, spot[1]};
      } else if (slice == cmb::Slice::Normal) {
        made = {0.0, 1.0, 0.0};
      }
      column.push(made);
    }
    return number;
  }

  [[nodiscard]] std::span<const double> value(cmb::Slice slice, uint32_t vertex) const {
    return vertex < first_ ? own_.at(slice)[vertex] : added_.at(slice)[vertex - first_];
  }
  [[nodiscard]] double place(uint32_t vertex, size_t axis) const {
    return value(cmb::Slice::Position, vertex)[axis];
  }

  [[nodiscard]] bool crosses(const cmb::Triangle &triangle, const Line &line) const {
    double across = 0.0;
    bool before = false;
    bool past = false;
    for (const uint32_t corner : triangle) {
      across += place(corner, 2 - line.axis) / 3.0;
      const double away = place(corner, line.axis) - line.at;
      before = before || away < -kOnLine;
      past = past || away > kOnLine;
    }
    return before && past && across >= line.low && across < line.high;
  }

  // The vertex where an edge meets the line, one for both the triangles that share the edge.
  uint32_t meeting(uint32_t a, uint32_t b, const Line &line) {
    const std::pair edge = std::minmax(a, b);
    if (const auto found = made_.find(edge); found != made_.end()) {
      return found->second;
    }
    const double from = place(edge.first, line.axis);
    const double share = (line.at - from) / (place(edge.second, line.axis) - from);
    const auto number = first_ + static_cast<uint32_t>(added_.at(cmb::Slice::Position).size());
    for (auto &[slice, column] : added_) {
      const auto start = value(slice, edge.first);
      const auto end = value(slice, edge.second);
      std::vector<double> mixed(column.width());
      for (size_t i = 0; i < mixed.size(); ++i) {
        mixed[i] = start[i] + (end[i] - start[i]) * share;
      }
      if (slice == cmb::Slice::Position) {
        mixed[line.axis] = line.at;
      }
      column.push(mixed);
    }
    made_.emplace(edge, number);
    return number;
  }

  // The way a triangle faces, of length 1; nothing for one without a face.
  [[nodiscard]] Vec3 facing(const cmb::Triangle &triangle) const {
    const auto at = [&](size_t corner) {
      return value(cmb::Slice::Position, triangle.at(corner));
    };
    const auto zero = at(0);
    const auto one = at(1);
    const auto two = at(2);
    const auto side = [&](size_t a, size_t b) {
      return (one[a] - zero[a]) * (two[b] - zero[b]) - (one[b] - zero[b]) * (two[a] - zero[a]);
    };
    Vec3 out{side(1, 2), side(2, 0), side(0, 1)};
    const double length = std::hypot(out[0], out[1], out[2]);
    for (double &part : out) {
      part = length > 0.0 ? part / length : 0.0;
    }
    return out;
  }

  // A vertex again, this far away.
  uint32_t moved(uint32_t vertex, const Vec3 &way) {
    const auto number = first_ + static_cast<uint32_t>(added_.at(cmb::Slice::Position).size());
    for (auto &[slice, column] : added_) {
      const auto from = value(slice, vertex);
      std::vector<double> copy(from.begin(), from.end());
      if (slice == cmb::Slice::Position) {
        for (size_t axis = 0; axis < way.size(); ++axis) {
          copy[axis] += way[axis];
        }
      }
      column.push(copy);
    }
    return number;
  }

  void addEdge(const std::vector<uint32_t> &part, const Line &line, double side, const Vec3 &way,
               std::vector<cmb::Triangle> &out) {
    const auto onLine = [&](uint32_t vertex) {
      return std::abs(place(vertex, line.axis) - line.at) <= kOnLine;
    };
    const auto leaning = [&](uint32_t vertex, const Lean &by) {
      Vec3 lean{way[0] * by.deep, way[1] * by.deep, way[2] * by.deep};
      lean.at(line.axis) += line.at + side * by.in - place(vertex, line.axis);
      return lean;
    };
    for (size_t i = 0; i < part.size(); ++i) {
      const uint32_t from = part[i];
      const uint32_t to = part[(i + 1) % part.size()];
      if (onLine(from) && onLine(to)) {
        const uint32_t fromBehind = moved(from, leaning(from, {.deep = 1.0, .in = kEdgeIn}));
        const uint32_t toBehind = moved(to, leaning(to, {.deep = 1.0, .in = kEdgeIn}));
        const uint32_t fromOver =
            moved(from, leaning(from, {.deep = kEdgeDeeper, .in = -kEdgeOver}));
        const uint32_t toOver = moved(to, leaning(to, {.deep = kEdgeDeeper, .in = -kEdgeOver}));
        out.push_back({to, from, fromBehind});
        out.push_back({to, fromBehind, toBehind});
        out.push_back({toBehind, fromBehind, fromOver});
        out.push_back({toBehind, fromOver, toOver});
        if (way[1] <= -kEdgeDown) {
          const size_t across = 2 - line.axis;
          Vec3 aside{};
          aside.at(across) = place(to, across) < place(from, across) ? kEdgeAside : -kEdgeAside;
          out.push_back({from, moved(from, aside), fromBehind});
          aside.at(across) = -aside.at(across);
          out.push_back({moved(to, aside), to, toBehind});
        }
      }
    }
  }

  // The triangle's part on each side of the line, as a fan, turned as it was.
  void cut(const cmb::Triangle &triangle, const Line &line, std::vector<cmb::Triangle> &out) {
    const Vec3 face = facing(triangle);
    const Vec3 way = face[1] > kFloorUp ? Vec3{0.0, -kEdgeDown, 0.0}
                                        : Vec3{-face[0] * kEdgeBehind, -face[1] * kEdgeBehind,
                                               -face[2] * kEdgeBehind};
    for (const double side : {-1.0, 1.0}) {
      std::vector<uint32_t> part;
      for (size_t i = 0; i < triangle.size(); ++i) {
        const uint32_t corner = triangle[i];
        const uint32_t next = triangle[(i + 1) % triangle.size()];
        const double here = (place(corner, line.axis) - line.at) * side;
        const double there = (place(next, line.axis) - line.at) * side;
        if (here >= -kOnLine) {
          part.push_back(corner);
        }
        if (std::min(here, there) < -kOnLine && std::max(here, there) > kOnLine) {
          part.push_back(meeting(corner, next, line));
        }
      }
      for (size_t i = 2; i < part.size(); ++i) {
        out.push_back({part[0], part[i - 1], part[i]});
      }
      addEdge(part, line, side, way, out);
    }
  }

  cmb::Columns own_;
  cmb::Columns added_;
  std::vector<cmb::Triangle> triangles_;
  uint32_t first_;
  std::map<std::pair<uint32_t, uint32_t>, uint32_t> made_;
  bool changed_ = false;
};

Bytes splitModel(Bytes data, const std::vector<Line> &lines, const Additions &additions) {
  const size_t shapes = cmb::Model::parse(data).shapes.size();
  for (size_t index = 0; index < shapes; ++index) {
    const cmb::Model model = cmb::Model::parse(data);
    const cmb::Shape &shape = model.shapes[index];
    if (!model.arrays(shape).contains(cmb::Slice::Position)) {
      continue;
    }
    Split split(model, shape);
    for (const Return &corner : additions.returns) {
      split.turn(corner);
    }
    for (const Plates &plates : additions.plates) {
      split.plate(plates);
    }
    for (const Top &top : additions.tops) {
      split.cover(top);
    }
    for (const Line &line : lines) {
      split.along(line);
    }
    for (const End &end : additions.ends) {
      split.close(end);
    }
    if (split.changed()) {
      data = cmb::Model::parse(model.withAdded(index, split.added(), split.indices()))
                 .withIndicesPacked();
    }
  }
  return data;
}

// The lines of a section, where a model stands at `centre`.
std::vector<Line> linesOf(size_t section, const Vec3 &centre) {
  const town::Offset &offset = town::kSections[section].offset;
  const std::array<double, 3> origin{offset.x + centre[0], offset.y + centre[1],
                                     offset.z + centre[2]};
  const auto here = static_cast<uint16_t>((town::kFirstSection + section) << town::kSectionShift);
  std::vector<Line> lines;
  for (const town::Passage &passage : town::kPassages) {
    if (!town::joins(passage, here)) {
      continue;
    }
    town::eachSeam(passage, town::Exits::IntoOne, [&](const town::Seam &seam) {
      const size_t axis = seam.axis == town::Axis::X ? 0 : 2;
      lines.push_back({.axis = axis,
                       .at = seam.line - origin.at(axis),
                       .low = seam.low - origin.at(2 - axis),
                       .high = seam.high - origin.at(2 - axis)});
    });
  }
  return lines;
}

// What its walls get besides, as linesOf.
Additions additionsOf(size_t section, const Vec3 &centre) {
  const town::Offset &offset = town::kSections[section].offset;
  const double x = offset.x + centre[0];
  const double y = offset.y + centre[1];
  const double z = offset.z + centre[2];
  Additions additions;
  for (Return corner : kReturns) {
    if (corner.section == section) {
      corner.x -= x;
      corner.line -= x;
      corner.z -= z;
      corner.to -= z;
      additions.returns.push_back(corner);
    }
  }
  for (Plates plates : kPlates) {
    if (plates.section == section) {
      plates.line -= z;
      plates.top -= y;
      plates.from -= x;
      for (auto &spot : plates.ground) {
        spot = {spot[0] - x, spot[1] - y};
      }
      additions.plates.push_back(plates);
    }
  }
  for (End end : kEnds) {
    if (end.section == section) {
      end.line -= x;
      end.low -= z;
      end.high -= z;
      end.to -= z;
      additions.ends.push_back(end);
    }
  }
  for (Top top : kTops) {
    if (top.section == section) {
      top.height -= y;
      top.like = {top.like[0] - x, top.like[1] - z};
      for (auto &corner : top.corners) {
        corner = {corner[0] - x, corner[1] - z};
      }
      additions.tops.push_back(top);
    }
  }
  return additions;
}

} // namespace

std::optional<Bytes> splitRoom(std::string_view path, const Bytes &room) {
  const auto *const found =
      std::ranges::find_if(town::kSections, [&](const town::Section &section) {
        return path == section.room;
      });
  if (found == std::end(town::kSections)) {
    return std::nullopt;
  }
  const auto section = static_cast<size_t>(found - std::begin(town::kSections));
  Bytes data = room;
  const size_t count = zsi::Room::parse(data).models().size();
  for (size_t i = 0; i < count; ++i) {
    const zsi::Room current = zsi::Room::parse(data);
    const size_t at = current.models()[i];
    const Bytes model = cmb::Model::parse(current.from(at)).data;
    const Vec3 centre = current.centreOf(at);
    const Bytes split = splitModel(model, linesOf(section, centre), additionsOf(section, centre));
    if (split != model) {
      data = current.withModel(at, split);
    }
  }
  return data;
}

} // namespace z3d::setup::seams
