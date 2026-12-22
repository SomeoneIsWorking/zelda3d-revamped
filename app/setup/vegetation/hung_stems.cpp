#include "vegetation/leaves.hpp"
#include "vegetation/moss.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace z3d::setup::vegetation {
namespace {

struct Look {
  HungLook leaves;
  // A stem's length against the painted one's.
  Range longer;
  // Whether another strand hangs beside each stem.
  bool beside;
};

constexpr Look kStems{{{2.5, 4.5}, {0.0, 0.3}}, {1.0, 1.0}, false};
constexpr Look kIvy{{kIvyLeaf, {0.0, 1.0}}, {1.2, 1.6}, true};
// The strand beside a stem: this far to one side, this share of its length.
constexpr Range kBeside{3.0, 6.0};
constexpr Range kBesideShare{0.4, 0.8};
// The last steps of a stem curl out and up into a hook, by this angle at its tip.
constexpr size_t kHookSteps = 3;
constexpr double kHook = 110 * (std::numbers::pi / 180.0);
constexpr double kNone = 1e-9;

using Line = std::vector<Vec3>;

// The line's points every kStemStep along it, the first kept.
Line resampled(const Line &line) {
  Line out{line.front()};
  double left = kStemStep;
  for (size_t point = 0; point + 1 < line.size(); ++point) {
    const Vec3 along = sub(line[point + 1], line[point]);
    const double span = length(along);
    double at = 0.0;
    while (span - at >= left) {
      at += left;
      out.push_back(add(line[point], scale(along, at / span)));
      left = kStemStep;
    }
    left -= span - at;
  }
  return out;
}

// Grown past the painted length, a little astray.
void lengthen(Line &line, double longer, PythonRandom &pick) {
  const auto more =
      static_cast<int>(roundEven(static_cast<double>(line.size() - 1) * (longer - 1)));
  for (int step = 0; step < more; ++step) {
    const Vec3 way{pick.uniform(-0.4, 0.4), -kStemStep, pick.uniform(-0.4, 0.4)};
    line.push_back(add(line.back(), way));
  }
}

// The last steps turned toward `turn` and up.
void hook(Line &line, const Vec3 &turn) {
  // Whole steps before the first that turns: below 0 for a line shorter than the hook.
  const double before = static_cast<double>(line.size()) - kHookSteps - 1;
  const size_t from = line.size() > kHookSteps ? line.size() - kHookSteps : 0;
  for (size_t k = std::max<size_t>(1, from); k < line.size(); ++k) {
    const double share = (static_cast<double>(k) - before) / kHookSteps;
    const double angle = kHook * share;
    const Vec3 way = add(scale({0.0, -1.0, 0.0}, std::cos(angle)), scale(turn, std::sin(angle)));
    line[k] = add(line[k - 1], scale(way, kStemStep * (1 - 0.3 * share)));
  }
}

} // namespace

std::vector<Instance> hungStems(const std::vector<HangingStem> &stems, std::string_view seed,
                                HangingStyle style) {
  const Look &look = style == HangingStyle::Ivy ? kIvy : kStems;
  PythonRandom pick(seed);
  std::vector<Instance> out;
  for (const HangingStem &stem : stems) {
    // Across the wall.
    const Vec3 side =
        length(stem.out) > kNone ? unit(cross({0.0, 1.0, 0.0}, stem.out)) : Vec3{1.0, 0.0, 0.0};
    std::vector<Line> lines{stem.points};
    if (look.beside) {
      const double way = eitherSide(pick);
      const Vec3 shift = scale(side, way * drawn(pick, kBeside));
      const double share = drawn(pick, kBesideShare);
      const double count = roundEven(static_cast<double>(stem.points.size()) * share);
      Line &beside = lines.emplace_back(stem.points.begin(),
                                        stem.points.begin() + std::max(2, static_cast<int>(count)));
      for (Vec3 &point : beside) {
        point = add(point, shift);
      }
    }
    for (const Line &painted : lines) {
      Line line = resampled(painted);
      lengthen(line, drawn(pick, look.longer), pick);
      if (line.size() < 2) {
        continue;
      }
      hook(line, unit(add(stem.out, scale(side, 0.6 * eitherSide(pick)))));
      Stem hung;
      for (size_t k = 0; k < line.size(); ++k) {
        const double share = static_cast<double>(k) / static_cast<double>(line.size() - 1);
        hung.push_back({line[k], stem.out, stem.color, share});
      }
      appendLeavedHanging(out, hung, look.leaves, pick);
    }
  }
  return out;
}

} // namespace z3d::setup::vegetation
