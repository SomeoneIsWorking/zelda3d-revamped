#include "vegetation/chains.hpp"

#include "formats/zar.hpp"
#include "models/cmb.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <ranges>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace z3d::setup::vegetation {
namespace {

// The cards' art is the texture's right half, the eye's the left.
constexpr double kCardLeft = 0.5;
// A link in the painted one's pitch: its length and width over all, and its iron's thickness. Taut,
// a link's inner length is the pitch between two.
constexpr double kLength = 1.59;
constexpr double kWidth = 1.0;
constexpr double kThick = 0.295;
// The game's eye: its ring's radius and its iron's.
constexpr double kEye = 8.5;
constexpr double kEyeThick = 3.4;
// Points around the iron, along half a link's turn, and along the eye.
constexpr uint32_t kAround = 8;
constexpr int kTurn = 6;
constexpr int kEyeAlong = 24;
// The texture's plain iron, on the painted link's left bar: walked there and back, so nothing
// wraps.
constexpr Vec2 kIronU{0.535, 0.665};
constexpr Vec2 kIronV{0.3, 0.7};
// The iron facing a link's own hole, against its outside, in the vertex colour.
constexpr double kInside = 0.55;
// The eye's vertex colour outside: about the mean of the game's own.
constexpr double kEyeLight = 0.5;

// A shape's piece of a card: from `low` to `high` in the texture's repeats, its middle line there
// and its colour.
struct Strip {
  size_t shape = 0;
  double low = 0.0;
  double high = 0.0;
  Vec3 start{};
  Vec3 end{};
  double color = 0.0;

  [[nodiscard]] Vec3 at(double v) const {
    return add(start, scale(sub(end, start), (v - low) / (high - low)));
  }
};
// Along the chain.
using Strips = std::vector<Strip>;

struct Chain {
  // The card nearest the eye first.
  std::array<Strips, 2> cards;
  // Every shape, and whether it draws the eye.
  std::map<size_t, bool> eyes;
};

struct Drawn {
  cmb::Columns vertices = cmb::columnsFor(
      {cmb::Slice::Position, cmb::Slice::Normal, cmb::Slice::Color, cmb::Slice::Tex0});
  cmb::Indices indices;
};

// A point of a link's middle line, and the way out of the link there.
struct Bend {
  Vec3 point{};
  Vec3 out{};
};
using Loop = std::vector<Bend>;

cmb::Column needed(const cmb::Model &model, const cmb::Shape &shape, cmb::Slice slice) {
  auto found = model.vertices(shape, slice);
  if (!found) {
    throw std::runtime_error(model.name + ": a chain's shape lacks what its links take");
  }
  return std::move(*found);
}

// The middle of the vertices whose texture row is `v`.
Vec3 middleAt(const std::set<uint32_t> &corners, const cmb::Column &positions,
              const cmb::Column &uvs, double v) {
  constexpr double kSameRow = 0.01;
  Vec3 total{};
  int count = 0;
  for (const uint32_t corner : corners) {
    if (std::fabs(uvs[corner][1] - v) < kSameRow) {
      total = add(total, positions.vec3(corner));
      ++count;
    }
  }
  return {total[0] / count, total[1] / count, total[2] / count};
}

Strip stripOf(size_t shape, const std::set<uint32_t> &corners, const cmb::Column &positions,
              const cmb::Column &uvs, const cmb::Column &colors) {
  Strip out;
  out.shape = shape;
  out.low = std::numeric_limits<double>::infinity();
  out.high = -out.low;
  double light = 0.0;
  for (const uint32_t corner : corners) {
    out.low = std::min(out.low, uvs[corner][1]);
    out.high = std::max(out.high, uvs[corner][1]);
    light += colors[corner][0] + colors[corner][1] + colors[corner][2];
  }
  out.start = middleAt(corners, positions, uvs, out.low);
  out.end = middleAt(corners, positions, uvs, out.high);
  out.color = light / static_cast<double>(corners.size() * 3);
  return out;
}

Chain chainOf(const cmb::Model &model) {
  // By which way a card faces, in quarters.
  using Facing = std::array<int, 3>;
  std::map<Facing, Strips> cards;
  Chain out;
  for (const cmb::Mesh &mesh : model.meshes) {
    const cmb::Shape &shape = model.shapes.at(mesh.shape);
    const cmb::Column uvs = needed(model, shape, cmb::Slice::Tex0);
    const cmb::Column normals = needed(model, shape, cmb::Slice::Normal);
    std::map<Facing, std::set<uint32_t>> faces;
    bool &eye = out.eyes[mesh.shape];
    for (const cmb::Triangle &triangle : model.triangles(shape)) {
      if (std::ranges::any_of(triangle, [&](uint32_t corner) {
            return uvs[corner][0] < kCardLeft;
          })) {
        eye = true;
        continue;
      }
      const Vec3 normal = normals.vec3(triangle[0]);
      const auto quarters = [](double part) {
        return static_cast<int>(roundEven(part * 4));
      };
      faces[{quarters(normal[0]), quarters(normal[1]), quarters(normal[2])}].insert(
          triangle.begin(), triangle.end());
    }
    const cmb::Column positions = needed(model, shape, cmb::Slice::Position);
    const cmb::Column colors = needed(model, shape, cmb::Slice::Color);
    for (const auto &[facing, corners] : faces) {
      cards[facing].push_back(stripOf(mesh.shape, corners, positions, uvs, colors));
    }
  }
  if (cards.size() != out.cards.size()) {
    throw std::runtime_error(model.name + ": " + std::to_string(cards.size()) +
                             " cards of links, not 2");
  }
  std::ranges::transform(cards, out.cards.begin(), [](auto &card) {
    std::ranges::sort(card.second, {}, &Strip::low);
    return std::move(card.second);
  });
  std::ranges::sort(out.cards, {}, [](const Strips &card) {
    return std::ranges::min(card | std::views::transform([](const Strip &strip) {
                              return length(strip.start);
                            }));
  });
  return out;
}

// 0 to 1 and back, once in each whole.
double folded(double share) {
  share = std::fmod(share, 1.0);
  return share <= 0.5 ? 2.0 * share : 2.0 - 2.0 * share;
}

double between(const Vec2 &ends, double share) {
  return ends[0] + (ends[1] - ends[0]) * share;
}

// Round iron along `loop`, which lies in the plane `across` is normal to, its texture walked twice
// there and back along it. `light` is the vertex colour outside at a place.
void appendIron(Drawn &out, const Loop &loop, const Vec3 &across, double radius,
                const std::function<double(const Vec3 &)> &light) {
  constexpr double kRepeats = 2;
  const auto first = static_cast<uint32_t>(out.vertices.at(cmb::Slice::Position).size());
  const auto along = static_cast<uint32_t>(loop.size());
  for (uint32_t step = 0; step < along; ++step) {
    const Bend &bend = loop[step];
    for (uint32_t turn = 0; turn < kAround; ++turn) {
      const double angle = 2.0 * std::numbers::pi * turn / kAround;
      const Vec3 normal = add(scale(bend.out, std::cos(angle)), scale(across, std::sin(angle)));
      const Vec3 place = add(bend.point, scale(normal, radius));
      const double shade =
          light(place) * (kInside + (1.0 - kInside) * (0.5 + 0.5 * std::cos(angle)));
      out.vertices.at(cmb::Slice::Position).push(place);
      out.vertices.at(cmb::Slice::Normal).push(normal);
      out.vertices.at(cmb::Slice::Color).push({shade, shade, shade, 1.0});
      out.vertices.at(cmb::Slice::Tex0)
          .push({between(kIronU, folded(static_cast<double>(turn) / kAround)),
                 between(kIronV, folded(kRepeats * step / along))});
    }
  }
  // Outward faces run the same way round whichever way the loop does.
  const Vec3 ahead = sub(loop[1].point, loop[0].point);
  const bool flips = dot(cross(loop[0].out, across), ahead) > 0.0;
  for (uint32_t step = 0; step < along; ++step) {
    const uint32_t here = first + step * kAround;
    const uint32_t next = first + (step + 1) % along * kAround;
    for (uint32_t turn = 0; turn < kAround; ++turn) {
      const uint32_t beside = (turn + 1) % kAround;
      const uint32_t a = here + turn;
      const uint32_t b = next + turn;
      const uint32_t c = here + beside;
      const uint32_t d = next + beside;
      if (flips) {
        out.indices.insert(out.indices.end(), {a, c, b, b, c, d});
      } else {
        out.indices.insert(out.indices.end(), {a, b, c, b, d, c});
      }
    }
  }
}

// Two sides joined by half circles, from the middle of a side. A link's quarters are alike, so its
// texture folds at the middles.
Loop linkAt(const Vec3 &centre, const Vec3 &ahead, const Vec3 &side, double pitch) {
  const double turn = (kWidth - kThick) * pitch / 2.0;
  const double half = (kLength - kThick) * pitch / 2.0 - turn;
  Loop out;
  for (const auto &[end, begin] : {Vec2{1.0, 0.0}, Vec2{-1.0, std::numbers::pi}}) {
    out.push_back({add(centre, scale(side, turn * end)), scale(side, end)});
    for (int step = 0; step <= kTurn; ++step) {
      const double angle = begin + std::numbers::pi * step / kTurn;
      const Vec3 way = add(scale(side, std::cos(angle)), scale(ahead, std::sin(angle)));
      out.push_back({add(add(centre, scale(ahead, half * end)), scale(way, turn)), way});
    }
  }
  return out;
}

// The colour along the first card, between its strips' middles.
class Light {
public:
  Light(const Strips &card, const Vec3 &ahead) : base_(card.front().start), ahead_(ahead) {
    for (const Strip &strip : card) {
      stops_.emplace_back(along(scale(add(strip.start, strip.end), 0.5)), strip.color);
    }
  }

  // Both cards' middle lines are the chain's, so how far along a place is finds its colour.
  double operator()(const Vec3 &place) const {
    const double at = along(place);
    const auto next = std::ranges::upper_bound(stops_, at, {}, &std::pair<double, double>::first);
    if (next == stops_.begin()) {
      return stops_.front().second;
    }
    const auto &[from, color] = *(next - 1);
    if (next == stops_.end()) {
      return color;
    }
    return (next->second - color) / (next->first - from) * (at - from) + color;
  }

private:
  [[nodiscard]] double along(const Vec3 &place) const {
    return dot(sub(place, base_), ahead_);
  }

  Vec3 base_;
  Vec3 ahead_;
  std::vector<std::pair<double, double>> stops_;
};

// The ring the first link goes across: it stands in the plane its card hangs along.
void appendEye(Drawn &out) {
  Loop ring;
  for (int step = 0; step < kEyeAlong; ++step) {
    const double angle = 2.0 * std::numbers::pi * step / kEyeAlong;
    const Vec3 way{0.0, std::cos(angle), std::sin(angle)};
    ring.push_back({scale(way, kEye), way});
  }
  appendIron(out, ring, {1.0, 0.0, 0.0}, kEyeThick, [](const Vec3 &) {
    return kEyeLight;
  });
}

std::map<size_t, Drawn> drawnLinks(const cmb::Model &model) {
  const Chain chain = chainOf(model);
  std::map<size_t, Drawn> out;
  for (const auto &[shape, eye] : chain.eyes) {
    out.try_emplace(shape);
  }
  const Strips &nearest = chain.cards[0];
  const Vec3 whole = sub(nearest.back().end, nearest.front().start);
  // Two links to a repeat of the texture.
  const double pitch = length(whole) / (nearest.back().high - nearest.front().low) / 2.0;
  const Vec3 ahead = unit(whole);
  const Vec3 across = unit(sub({1.0, 0.0, 0.0}, scale(ahead, ahead[0])));
  const std::array sides{across, cross(ahead, across)};
  const Light light(nearest, ahead);
  for (size_t card = 0; card < sides.size(); ++card) {
    const Vec3 normal = cross(ahead, sides[card]);
    for (const Strip &strip : chain.cards[card]) {
      for (double v = std::ceil(strip.low - 0.5) + 0.5; v < strip.high; v += 1.0) {
        appendIron(out.at(strip.shape), linkAt(strip.at(v), ahead, sides[card], pitch), normal,
                   kThick * pitch / 2.0, light);
      }
    }
  }
  if (std::ranges::count(chain.eyes, true, &std::pair<const size_t, bool>::second) != 1) {
    throw std::runtime_error(model.name + ": not one shape with an eye");
  }
  const auto eye = std::ranges::find(chain.eyes, true, &std::pair<const size_t, bool>::second);
  appendEye(out.at(eye->first));
  return out;
}

} // namespace

Bytes linkedChain(const Bytes &archive, std::string_view model) {
  cmb::Model linked = cmb::Model::parse(zar::read(archive, model));
  for (const auto &[shape, drawn] : drawnLinks(linked)) {
    linked = cmb::Model::parse(linked.withShape(shape, drawn.vertices, drawn.indices));
  }
  return zar::replaced(archive, model, linked.data);
}

} // namespace z3d::setup::vegetation
