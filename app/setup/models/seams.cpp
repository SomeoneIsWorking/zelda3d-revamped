#include "models/seams.hpp"

#include "models/cmb.hpp"
#include "models/zsi.hpp"

#include <mm3d/town_plan.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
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

// Two sections' steps need not meet at one height. A floor's edge on the line goes on this far
// down, past the highest step, and leans this far in under it, which keeps it with its own side
// where the patch cuts (model_cut.cpp).
constexpr double kEdgeDown = 12.0;
constexpr double kEdgeIn = 2.0;
constexpr double kFloorUp = 0.8;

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
        addPiece({from, to},
                 {further(edge, from, along, 0.0, false), further(edge, to, along, 0.0, false)});
        addPiece(
            {further(edge, from, along, 0.0, true), further(edge, to, along, 0.0, true)},
            {further(edge, from, along, across, true), further(edge, to, along, across, true)});
        changed_ = true;
      }
    }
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

  // What lies between an edge, as its triangle goes round it, and the same edge further on.
  void addPiece(const std::array<uint32_t, 2> &edge, const std::array<uint32_t, 2> &next) {
    triangles_.push_back({edge[1], edge[0], next[0]});
    triangles_.push_back({edge[1], next[0], next[1]});
  }

  // A vertex of the edge again, this far along the wall and then across, its pictures going on as
  // they come along the wall. Round the corner it faces along x.
  uint32_t further(const Edge &edge, uint32_t vertex, double along, double across, bool round) {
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

  [[nodiscard]] bool isFloor(const cmb::Triangle &triangle) const {
    const auto at = [&](size_t corner) {
      return value(cmb::Slice::Position, triangle.at(corner));
    };
    const auto zero = at(0);
    const auto one = at(1);
    const auto two = at(2);
    const auto side = [&](size_t a, size_t b) {
      return (one[a] - zero[a]) * (two[b] - zero[b]) - (one[b] - zero[b]) * (two[a] - zero[a]);
    };
    const double up = side(2, 0);
    return up > kFloorUp * std::hypot(side(1, 2), up, side(0, 1));
  }

  // A vertex on the line again, at the lower end of its floor's edge.
  uint32_t below(uint32_t vertex, const Line &line, double side) {
    const auto number = first_ + static_cast<uint32_t>(added_.at(cmb::Slice::Position).size());
    for (auto &[slice, column] : added_) {
      const auto from = value(slice, vertex);
      std::vector<double> copy(from.begin(), from.end());
      if (slice == cmb::Slice::Position) {
        copy[1] -= kEdgeDown;
        copy[line.axis] = line.at + side * kEdgeIn;
      }
      column.push(copy);
    }
    return number;
  }

  void addEdge(const std::vector<uint32_t> &part, const Line &line, double side,
               std::vector<cmb::Triangle> &out) {
    const auto onLine = [&](uint32_t vertex) {
      return std::abs(place(vertex, line.axis) - line.at) <= kOnLine;
    };
    for (size_t i = 0; i < part.size(); ++i) {
      const uint32_t from = part[i];
      const uint32_t to = part[(i + 1) % part.size()];
      if (onLine(from) && onLine(to)) {
        const uint32_t fromBelow = below(from, line, side);
        const uint32_t toBelow = below(to, line, side);
        out.push_back({to, from, fromBelow});
        out.push_back({to, fromBelow, toBelow});
      }
    }
  }

  // The triangle's part on each side of the line, as a fan, turned as it was.
  void cut(const cmb::Triangle &triangle, const Line &line, std::vector<cmb::Triangle> &out) {
    const bool floor = isFloor(triangle);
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
      if (floor) {
        addEdge(part, line, side, out);
      }
    }
  }

  cmb::Columns own_;
  cmb::Columns added_;
  std::vector<cmb::Triangle> triangles_;
  uint32_t first_;
  std::map<std::pair<uint32_t, uint32_t>, uint32_t> made_;
  bool changed_ = false;
};

Bytes splitModel(Bytes data, const std::vector<Line> &lines, const std::vector<Return> &returns) {
  const size_t shapes = cmb::Model::parse(data).shapes.size();
  for (size_t index = 0; index < shapes; ++index) {
    const cmb::Model model = cmb::Model::parse(data);
    const cmb::Shape &shape = model.shapes[index];
    if (!model.arrays(shape).contains(cmb::Slice::Position)) {
      continue;
    }
    Split split(model, shape);
    for (const Return &corner : returns) {
      split.turn(corner);
    }
    for (const Line &line : lines) {
      split.along(line);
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
    const town::Seam seam = town::seamOf(passage, town::Exits::IntoOne);
    const size_t axis = seam.axis == town::Axis::X ? 0 : 2;
    lines.push_back({.axis = axis,
                     .at = seam.line - origin.at(axis),
                     .low = seam.low - origin.at(2 - axis),
                     .high = seam.high - origin.at(2 - axis)});
  }
  return lines;
}

// Its walls that go on across, as linesOf.
std::vector<Return> returnsOf(size_t section, const Vec3 &centre) {
  const town::Offset &offset = town::kSections[section].offset;
  std::vector<Return> returns;
  for (Return corner : kReturns) {
    if (corner.section == section) {
      corner.x -= offset.x + centre[0];
      corner.line -= offset.x + centre[0];
      corner.z -= offset.z + centre[2];
      corner.to -= offset.z + centre[2];
      returns.push_back(corner);
    }
  }
  return returns;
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
    const Bytes split = splitModel(model, linesOf(section, centre), returnsOf(section, centre));
    if (split != model) {
      data = current.withModel(at, split);
    }
  }
  return data;
}

} // namespace z3d::setup::seams
