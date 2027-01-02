#include "models/stone_flight.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>
#include <iterator>

namespace z3d::setup::stairs {
namespace {

// World units one stone tile spans across the flight.
constexpr double kTile = 44.0;
// The stone's nose line in v: the tread runs from it down to 0 at its back, the riser from it up to
// 1 at its foot (sets/stairs/stone.svg's row 97 of 256).
constexpr double kNose = 0.62;
// Shades by face: lit treads, risers less, side faces least.
constexpr double kTread = 1.0;
constexpr double kRiser = 0.72;
constexpr double kSide = 0.55;
// Ramp triangles whose normals are this close are one plane.
constexpr double kCoplanar = 0.98;
// Samples across a flight where its painted curbs are read; a span narrower than kLeastSpan joins
// its neighbours.
constexpr int kSamples = 256;
constexpr double kLeastSpan = 1.0;
// This near half a step more, a flight takes the lower number: two rooms that both have it, one a
// hair higher, get the same steps (Clock Town's from South to East, 100.4 and 100 high).
constexpr double kHalfAtMost = 0.6;

int stepsIn(double height, double rise) {
  const double steps = height / rise;
  const double whole = std::floor(steps);
  return std::max(1, static_cast<int>(steps - whole > kHalfAtMost ? whole + 1 : whole));
}

} // namespace

std::optional<Flight> Flight::laid(const std::vector<Ramp> &ramps, std::vector<size_t> members,
                                   const Vec3 &normals, double rise) {
  const double across = hypot({normals[0], normals[2]});
  if (across < kStoneEpsilon) {
    return std::nullopt;
  }
  constexpr double kFar = std::numeric_limits<double>::infinity();
  Flight out;
  out.uphill_ = {-normals[0] / across, -normals[2] / across};
  const auto [hx, hz] = out.uphill_;
  out.lowA_ = out.lowC_ = out.lowY_ = kFar;
  out.highA_ = out.highC_ = out.highY_ = -kFar;
  for (const size_t member : members) {
    out.ramps_.push_back(ramps[member]);
    for (const auto &[x, y, z] : ramps[member].positions) {
      const double a = hx * x + hz * z;
      const double c = hz * x - hx * z;
      out.lowA_ = std::min(out.lowA_, a);
      out.highA_ = std::max(out.highA_, a);
      out.lowC_ = std::min(out.lowC_, c);
      out.highC_ = std::max(out.highC_, c);
      out.lowY_ = std::min(out.lowY_, y);
      out.highY_ = std::max(out.highY_, y);
    }
  }
  out.members_ = std::move(members);
  if (std::min({out.highA_ - out.lowA_, out.highC_ - out.lowC_, out.highY_ - out.lowY_}) < 1) {
    return std::nullopt;
  }
  out.steps_ = stepsIn(out.highY_ - out.lowY_, rise);
  out.spans_ = out.spansRead();
  return out;
}

Vec3 Flight::world(const Place &place) const {
  const auto [hx, hz] = uphill_;
  return {hx * place.a + hz * place.c, place.y, hz * place.a - hx * place.c};
}

double Flight::rampY(double a) const {
  return lowY_ + (a - lowA_) / (highA_ - lowA_) * (highY_ - lowY_);
}

const Ramp *Flight::under(double x, double z) const {
  for (const Ramp &ramp : ramps_) {
    if (const auto w = ramp.weights(x, z); w && std::ranges::min(*w) >= -1e-4) {
      return &ramp;
    }
  }
  return nullptr;
}

const Ramp &Flight::nearest(double x, double z) const {
  if (const Ramp *ramp = under(x, z)) {
    return *ramp;
  }
  return *std::ranges::min_element(ramps_, {}, [&](const Ramp &ramp) {
    const auto &[a, b, c] = ramp.positions;
    return hypot({sum({a[0], b[0], c[0]}) / 3 - x, sum({a[2], b[2], c[2]}) / 3 - z});
  });
}

std::vector<Flight::Span> Flight::spansRead() const {
  // Read from the triangle under each sample along the middle: a flight is often strips with their
  // own u.
  const Profile &paint = ramps_[0].profile;
  const double middle = (lowA_ + highA_) / 2;
  const double width = (highC_ - lowC_) / kSamples;
  const auto addTo = [](std::vector<Span> &spans, const Span &span) {
    if (!spans.empty() && spans.back().curb == span.curb) {
      spans.back().high = span.high;
    } else {
      spans.push_back(span);
    }
  };
  std::vector<Span> spans;
  for (int i = 0; i < kSamples; ++i) {
    bool curb = false;
    if (paint.first > 0 || paint.last < 1) {
      const Vec3 at = world({middle, 0.0, lowC_ + (i + 0.5) * width});
      if (const Ramp *ramp = under(at[0], at[2])) {
        const double u = modulo(ramp->uv(at[0], at[2])[0], 1.0);
        curb = u < paint.first || u > paint.last;
      }
    }
    addTo(spans, {lowC_ + i * width, i + 1 == kSamples ? highC_ : lowC_ + (i + 1) * width, curb});
  }
  while (spans.size() > 1) {
    const auto thin = std::ranges::find_if(spans, [](const Span &span) {
      return span.high - span.low < kLeastSpan;
    });
    if (thin == spans.end()) {
      break;
    }
    if (thin != spans.begin()) {
      std::prev(thin)->high = thin->high;
    } else {
      std::next(thin)->low = thin->low;
    }
    spans.erase(thin);
    std::vector<Span> merged;
    for (const Span &span : spans) {
      addTo(merged, span);
    }
    spans = std::move(merged);
  }
  return spans;
}

std::vector<StoneFace> Flight::faces() const {
  const double da = (highA_ - lowA_) / steps_;
  const double dy = (highY_ - lowY_) / steps_;
  const auto [hx, hz] = uphill_;
  const Vec3 up{0.0, 1.0, 0.0};
  const Vec3 down{-hx, 0.0, -hz};
  std::vector<StoneFace> out;
  using Stone = std::optional<std::vector<Vec2>>;
  const auto add = [&](std::initializer_list<Place> places, const Vec3 &facing, double shade,
                       Stone stone, bool solid) {
    Polygon corners;
    for (const Place &place : places) {
      corners.push_back(world(place));
    }
    out.push_back({std::move(corners), facing, shade, std::move(stone), solid});
  };
  // A side of a span: where it is across the flight, which way it faces, whether it is the
  // flight's own and whether treads stand beside it.
  struct Side {
    double at;
    Vec3 facing;
    bool open;
    bool beside;
  };
  for (size_t n = 0; n < spans_.size(); ++n) {
    const auto &[c0, c1, curb] = spans_[n];
    const double s0 = c0 / kTile;
    const double s1 = c1 / kTile;
    const bool first = n == 0;
    const bool last = n + 1 == spans_.size();
    const std::array<Side, 2> sides{Side{c0, {-hz, 0.0, hx}, first, !first && !spans_[n - 1].curb},
                                    Side{c1, {hz, 0.0, -hx}, last, !last && !spans_[n + 1].curb}};
    const std::vector<Vec2> riser{{s0, 1.0}, {s0, kNose}, {s1, kNose}, {s1, 1.0}};
    for (int k = 0; k < steps_; ++k) {
      const double a0 = lowA_ + k * da;
      const double a1 = lowA_ + (k + 1) * da;
      const double ramp0 = rampY(a0);
      const double ramp1 = rampY(a1);
      const double y = ramp0 + dy;
      if (!curb) {
        add({{a0, y, c0}, {a1, y, c0}, {a1, y, c1}, {a0, y, c1}}, up, kTread,
            std::vector<Vec2>{{s0, kNose}, {s0, 0.0}, {s1, 0.0}, {s1, kNose}}, true);
        // The last tread meets the landing: no riser behind it.
        if (k + 1 < steps_) {
          add({{a1, y, c0}, {a1, y + dy, c0}, {a1, y + dy, c1}, {a1, y, c1}}, down, kRiser, riser,
              true);
        }
        for (const Side &side : sides) {
          if (side.open) {
            add({{a0, ramp0, side.at}, {a0, y, side.at}, {a1, y, side.at}}, side.facing, kSide,
                std::vector<Vec2>{{a0 / kTile, 1.0}, {a0 / kTile, kNose}, {a1 / kTile, kNose}},
                false);
          }
        }
        continue;
      }
      const double top0 = std::min(ramp0 + dy, highY_);
      const double top1 = std::min(ramp1 + dy, highY_);
      add({{a0, top0, c0}, {a1, top1, c0}, {a1, top1, c1}, {a0, top0, c1}}, up, kTread,
          std::nullopt, true);
      for (const Side &side : sides) {
        if (side.open) {
          add({{a0, ramp0, side.at},
               {a1, ramp1, side.at},
               {a1, top1, side.at},
               {a0, top0, side.at}},
              side.facing, kRiser, std::nullopt, false);
        } else if (side.beside && top1 > top0 + kKey) {
          // Above the tread beside it, which is level at top0.
          add({{a0, top0, side.at}, {a1, top0, side.at}, {a1, top1, side.at}}, side.facing, kRiser,
              std::nullopt, false);
        }
      }
    }
    add({{lowA_, lowY_, c0}, {lowA_, lowY_ + dy, c0}, {lowA_, lowY_ + dy, c1}, {lowA_, lowY_, c1}},
        down, kRiser, curb ? Stone() : Stone(riser), true);
  }
  return out;
}

std::vector<Flight> flightsOf(const std::vector<Ramp> &ramps, double rise) {
  std::vector<Vec3> normals;
  std::map<std::tuple<std::string, size_t, Key>, std::vector<size_t>> corners;
  for (size_t i = 0; i < ramps.size(); ++i) {
    const auto &[a, b, c] = ramps[i].positions;
    const Vec3 normal = unit(cross(sub(b, a), sub(c, a)));
    normals.push_back(normal[1] >= 0 ? normal : Vec3{-normal[0], -normal[1], -normal[2]});
    for (const Vec3 &corner : ramps[i].positions) {
      corners[{ramps[i].shape.first, ramps[i].shape.second, keyOf(corner)}].push_back(i);
    }
  }
  Groups groups(ramps.size());
  for (const auto &[corner, found] : corners) {
    for (const size_t i : found) {
      if (dot(normals[i], normals[found[0]]) > kCoplanar) {
        groups.join(i, found[0]);
      }
    }
  }
  std::map<size_t, size_t> known;
  std::vector<std::vector<size_t>> members;
  for (size_t i = 0; i < ramps.size(); ++i) {
    const auto [place, first] = known.try_emplace(groups.of(i), members.size());
    if (first) {
      members.emplace_back();
    }
    members[place->second].push_back(i);
  }
  std::vector<Flight> out;
  for (std::vector<size_t> &group : members) {
    std::array<Sum, 3> normal;
    for (const size_t i : group) {
      for (size_t axis = 0; axis < 3; ++axis) {
        normal[axis].add(normals[i][axis]);
      }
    }
    if (auto flight =
            Flight::laid(ramps, std::move(group),
                         {normal[0].value(), normal[1].value(), normal[2].value()}, rise)) {
      out.push_back(*std::move(flight));
    }
  }
  return out;
}

} // namespace z3d::setup::stairs
