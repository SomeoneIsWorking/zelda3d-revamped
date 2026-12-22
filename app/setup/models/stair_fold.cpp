#include "models/stair_fold.hpp"

#include "models/polygons.hpp"
#include "models/stair_ramps.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <iterator>

namespace z3d::setup::stairs {
namespace {

// A closing face whose normal is flatter than this is upright.
constexpr double kUpright = 0.05;
// Edges whose lines pass this close to each other lie on one line.
constexpr double kLine = 1e-2;

// Every whole number and phase strictly between `low` and `high`, ascending.
std::vector<double> levels(double low, double high, const std::vector<double> &phases) {
  std::vector<double> out;
  const double first = std::floor(low) - 1;
  for (int step = 0; first + step - 1 <= high; ++step) {
    const double k = first + step;
    for (const double phase : phases) {
      if (low + kEpsilon < k + phase && k + phase < high - kEpsilon) {
        out.push_back(k + phase);
      }
    }
  }
  std::ranges::sort(out);
  return out;
}

void addQuad(std::vector<Face> &faces, const std::array<Vec3, 4> &quad,
             const std::array<Extra, 4> &extras) {
  const auto corner = [&](size_t i) {
    return Corner{quad[i], extras[i]};
  };
  faces.push_back({corner(0), corner(1), corner(2)});
  faces.push_back({corner(0), corner(2), corner(3)});
}

} // namespace

Fold::Fold(const std::vector<Vec3> &positions, const std::vector<Extra> &extras,
           const std::vector<Vec2> &uvs, const std::vector<cmb::Triangle> &triangles,
           const Profile &steps, std::optional<size_t> uvSlot)
    : profile_(steps), uvSlot_(uvSlot) {
  struct Shared {
    Vec3 along{};
    double count = 0.0;
  };
  // The ramps' corners; ramp triangles that share one are one flight.
  std::map<Key, size_t> known;
  std::vector<Shared> shared;
  Groups flights;
  const auto cornerOf = [&](uint32_t index) {
    const auto [place, first] = known.try_emplace(keyOf(positions.at(index)), known.size());
    if (first) {
      flights.add();
      shared.emplace_back();
    }
    return place->second;
  };
  for (const cmb::Triangle &triangle : triangles) {
    const auto [a, b, c] = triangle;
    const Corners corners{positions.at(a), positions.at(b), positions.at(c)};
    const auto d = climb(corners, {uvs.at(a)[1], uvs.at(b)[1], uvs.at(c)[1]}, steps);
    // A collision floor's pieces are wound either way.
    if (!d || (uvSlot && !facesUp(corners))) {
      continue;
    }
    for (const uint32_t index : triangle) {
      const size_t corner = cornerOf(index);
      shared[corner].along = add(shared[corner].along, *d);
      shared[corner].count += 1;
      flights.join(corner, cornerOf(a));
    }
  }
  std::vector<double> feet(shared.size(), std::numeric_limits<double>::infinity());
  for (const cmb::Triangle &triangle : triangles) {
    for (const uint32_t index : triangle) {
      if (const auto corner = known.find(keyOf(positions.at(index))); corner != known.end()) {
        double &foot = feet[flights.of(corner->second)];
        foot = std::min(foot, positions[index][1]);
      }
    }
  }
  for (const cmb::Triangle &triangle : triangles) {
    Piece piece;
    for (const uint32_t index : triangle) {
      Vertex vertex{positions[index],
                    extras.at(index),
                    uvs.at(index),
                    {},
                    -std::numeric_limits<double>::infinity()};
      if (const auto corner = known.find(keyOf(positions[index])); corner != known.end()) {
        const auto &[along, count] = shared[corner->second];
        vertex.along = {along[0] / count, along[1] / count, along[2] / count};
        vertex.foot = feet[flights.of(corner->second)];
      }
      piece.push_back(vertex);
    }
    triangles_.push_back(std::move(piece));
  }
}

Fold::Vertex Fold::mix(const Vertex &a, const Vertex &b, double f) {
  Vertex out{lerp(a.position, b.position, f), a.extra, lerp(a.uv, b.uv, f),
             lerp(a.along, b.along, f), std::max(a.foot, b.foot)};
  for (size_t i = 0; i < out.extra.size; ++i) {
    out.extra.values[i] += (b.extra.values[i] - a.extra.values[i]) * f;
  }
  return out;
}

std::vector<Fold::Piece> Fold::split(const Piece &polygon,
                                     const std::function<double(const Vertex &)> &coordinate,
                                     const std::vector<double> &phases) {
  std::vector<double> values;
  for (const Vertex &vertex : polygon) {
    values.push_back(coordinate(vertex));
  }
  const auto [least, most] = std::ranges::minmax(values);
  Piece rest = polygon;
  std::vector<Piece> pieces;
  for (const double level : levels(least, most, phases)) {
    Piece below;
    Piece above;
    std::vector<double> aboveValues;
    for (size_t i = 0; i < rest.size(); ++i) {
      const size_t next = (i + 1) % rest.size();
      if (values[i] <= level + kEpsilon) {
        below.push_back(rest[i]);
      }
      if (values[i] >= level - kEpsilon) {
        above.push_back(rest[i]);
        aboveValues.push_back(values[i]);
      }
      if ((values[i] - level) * (values[next] - level) < 0) {
        const Vertex cut =
            mix(rest[i], rest[next], (level - values[i]) / (values[next] - values[i]));
        below.push_back(cut);
        above.push_back(cut);
        aboveValues.push_back(coordinate(cut));
      }
    }
    if (below.size() >= 3) {
      pieces.push_back(std::move(below));
    }
    rest = std::move(above);
    values = std::move(aboveValues);
    if (rest.size() < 3) {
      break;
    }
  }
  if (rest.size() >= 3) {
    pieces.push_back(std::move(rest));
  }
  return pieces;
}

bool Fold::stepped(const Piece &piece) const {
  Sum total;
  for (const Vertex &vertex : piece) {
    total.add(vertex.uv[0]);
  }
  const double u = modulo(total.value() / static_cast<double>(piece.size()), 1.0);
  return profile_.first <= u && u <= profile_.last;
}

Vec2 Fold::foldedAt(double t) const {
  const auto &[crease, riser] = std::pair(profile_.crease, profile_.riser);
  const double step = std::floor(t - crease);
  const double within = t - crease - step;
  const double nose = crease + step + riser;
  if (within < riser) {
    return {nose, nose - 1 + within / riser};
  }
  return {nose + (within - riser) / (1 - riser), nose};
}

Vec3 Fold::place(const Vertex &vertex) const {
  const double t = height(vertex);
  const auto [across, up] = foldedAt(t);
  const Vec3 &d = vertex.along;
  const double scale = 1.0 / profile_.stepsPerTile;
  return {vertex.position[0] + d[0] * (across - t) * scale,
          std::max(vertex.position[1] + d[1] * (up - t) * scale, vertex.foot),
          vertex.position[2] + d[2] * (across - t) * scale};
}

std::array<Extra, 2> Fold::riserRows(const Vertex &vertex) const {
  if (!uvSlot_) {
    return {vertex.extra, vertex.extra};
  }
  const double crease = profile_.crease;
  const double riser = profile_.riser;
  const double t = height(vertex);
  const double up = foldedAt(t)[1];
  const double step = std::floor(up - crease - riser + kKey);
  std::array<Extra, 2> out{vertex.extra, vertex.extra};
  for (size_t i = 0; i < 2; ++i) {
    const double h = i == 0 ? up : t;
    out[i].values[*uvSlot_ + 1] =
        (crease + step + 1 + riser * (h - crease - riser - step)) / profile_.stepsPerTile;
  }
  return out;
}

Fold::Folded Fold::folded(bool wholeCurbs) const {
  std::vector<double> sides;
  for (const double side : {profile_.first, profile_.last}) {
    if (side > 0 && side < 1) {
      sides.push_back(side);
    }
  }
  const std::vector<double> rows{profile_.crease, profile_.crease + profile_.riser};
  Folded out;
  std::vector<Piece> steppedPieces;
  for (const Piece &triangle : triangles_) {
    for (const Piece &column : split(
             triangle,
             [](const Vertex &vertex) {
               return vertex.uv[0];
             },
             sides)) {
      // Cut like the steps beside it, a curb meets them corner to corner when drawn.
      const std::vector<Piece> pieces = wholeCurbs && !stepped(column)
                                            ? std::vector<Piece>{column}
                                            : split(
                                                  column,
                                                  [this](const Vertex &vertex) {
                                                    return height(vertex);
                                                  },
                                                  rows);
      for (const Piece &piece : pieces) {
        const bool folds = stepped(piece);
        std::vector<Corner> corners;
        for (const Vertex &vertex : piece) {
          corners.push_back({folds ? place(vertex) : vertex.position, vertex.extra});
        }
        std::ranges::copy(fan(corners), std::back_inserter(out.faces));
        if (folds) {
          steppedPieces.push_back(piece);
        }
      }
    }
  }
  // The edges by the line they lie on: pieces cut at different places share parts of an edge, not
  // whole edges.
  std::map<std::pair<Key, Key>, size_t> known;
  std::vector<std::vector<Edge>> lines;
  for (const Piece &piece : steppedPieces) {
    std::array<Sum, 3> middle;
    for (const Vertex &vertex : piece) {
      for (size_t axis = 0; axis < 3; ++axis) {
        middle[axis].add(vertex.position[axis]);
      }
    }
    const auto count = static_cast<double>(piece.size());
    const Vec3 inside{middle[0].value() / count, middle[1].value() / count,
                      middle[2].value() / count};
    for (size_t i = 0; i < piece.size(); ++i) {
      const Vertex *a = &piece[i];
      const Vertex *b = &piece[(i + 1) % piece.size()];
      Vec3 d = sub(b->position, a->position);
      const double size = length(d);
      if (size < kKey) {
        continue;
      }
      d = {d[0] / size, d[1] / size, d[2] / size};
      if (d < Vec3{}) {
        std::swap(a, b);
        d = {-d[0], -d[1], -d[2]};
      }
      const double start = dot(a->position, d);
      Key nearest{};
      for (size_t axis = 0; axis < 3; ++axis) {
        nearest[axis] =
            static_cast<int64_t>(roundEven((a->position[axis] - start * d[axis]) / kLine));
      }
      const auto [place, first] = known.try_emplace({keyOf(d), nearest}, lines.size());
      if (first) {
        lines.emplace_back();
      }
      lines[place->second].push_back({start, start + size, *a, *b, inside});
    }
  }
  for (const std::vector<Edge> &line : lines) {
    close(line, out);
  }
  return out;
}

void Fold::close(const std::vector<Edge> &line, Folded &out) const {
  // Two steps continue each other along an edge when they fold it to the same place. Ramps that
  // meet with their painted steps out of phase fold it to two: a face joins those. An edge with no
  // step beyond it is closed up to the ramp.
  std::set<double> ends;
  std::vector<size_t> joining(line.size());
  for (size_t i = 0; i < line.size(); ++i) {
    ends.insert({line[i].start, line[i].end});
    joining[i] = i;
  }
  std::ranges::stable_sort(joining, {}, [&](size_t i) {
    return line[i].start;
  });
  const std::vector<double> cuts(ends.begin(), ends.end());
  auto next = joining.begin();
  // The edges over each stretch between cuts, in the order found: those that start before it and
  // end after it.
  std::set<size_t> over;
  for (size_t cut = 0; cut + 1 < cuts.size(); ++cut) {
    const double low = cuts[cut];
    const double high = cuts[cut + 1];
    while (next != joining.end() && line[*next].start < low + kKey) {
      over.insert(*next++);
    }
    std::erase_if(over, [&](size_t i) {
      return line[i].end <= high - kKey;
    });
    if (high - low < kKey) {
      continue;
    }
    std::vector<std::array<Vertex, 2>> parts;
    for (const size_t i : over) {
      const auto &[start, end, a, b, inside] = line[i];
      parts.push_back(
          {mix(a, b, (low - start) / (end - start)), mix(a, b, (high - start) / (end - start))});
    }
    if (parts.size() == 1) {
      const auto &[a, b] = parts[0];
      const Vec3 &inside = line[*over.begin()].inside;
      const std::array<Vec3, 2> placed{place(a), place(b)};
      // Whether the edge folds away from its piece, seen from above.
      const Vec2 across{b.position[2] - a.position[2], a.position[0] - b.position[0]};
      const Vec3 movedA = sub(placed[0], a.position);
      const Vec3 movedB = sub(placed[1], b.position);
      const double away = sum({across[0] * movedA[0] + across[1] * movedA[2],
                               across[0] * movedB[0] + across[1] * movedB[2]}) /
                          2;
      const double side =
          across[0] * (inside[0] - a.position[0]) + across[1] * (inside[2] - a.position[2]);
      const std::array<Vec3, 4> quad{a.position, b.position, placed[1], placed[0]};
      if (away * side < -kKey * hypot({across[0], across[1]}) * std::fabs(side)) {
        const auto [lowA, highA] = riserRows(a);
        const auto [lowB, highB] = riserRows(b);
        addQuad(out.beyond, quad, {highA, highB, lowB, lowA});
      } else {
        addQuad(out.closing, quad, {a.extra, b.extra, b.extra, a.extra});
      }
    }
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
      const auto &[a, b] = parts[i];
      const auto &[c, d] = parts[i + 1];
      const std::array<Vec3, 4> quad{place(a), place(b), place(d), place(c)};
      if (keyOf(quad[0]) != keyOf(quad[3]) || keyOf(quad[1]) != keyOf(quad[2])) {
        addQuad(out.closing, quad, {a.extra, b.extra, d.extra, c.extra});
      }
    }
  }
}

std::vector<Face> Fold::drawn() const {
  Folded all = folded(false);
  std::vector<Face> out = std::move(all.faces);
  std::ranges::copy(all.beyond, std::back_inserter(all.closing));
  std::ranges::copy(all.closing, std::back_inserter(out));
  for (const auto &[a, b, c] : all.closing) {
    out.push_back({a, c, b});
  }
  return out;
}

std::vector<Face> Fold::floor() const {
  // A step's plan moves up the ramp as it folds, so the closing faces that are not upright fill the
  // plan it leaves at the ramp's foot; they face up. The upright ones are lower than the height the
  // game checks walls at. The ones past the ramp's top lie under the landing's floor, where they
  // stop a walking Link at its edge.
  const Folded all = folded(true);
  std::vector<Face> out = all.faces;
  for (const auto &[a, b, c] : all.closing) {
    const Vec3 normal = cross(sub(b.position, a.position), sub(c.position, a.position));
    if (std::fabs(normal[1]) > kUpright * length(normal)) {
      out.push_back(normal[1] > 0 ? Face{a, b, c} : Face{a, c, b});
    }
  }
  return out;
}

} // namespace z3d::setup::stairs
