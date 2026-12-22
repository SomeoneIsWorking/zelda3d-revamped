#include "vegetation/leaves.hpp"

#include <algorithm>
#include <numbers>
#include <optional>

namespace z3d::setup::vegetation {
namespace {

// Stem steps an instance of ivy spans: a leaf every step piles up too thick.
constexpr size_t kLeafEvery = 2;
// A leaf's width against its length.
constexpr Range kLeafWidth{0.85, 1.05};
// A leaf's brightness against the card's light where it stands.
constexpr Range kLeafBrightness{0.6, 1.0};
// A stem's tip has smaller leaves over its last instances, a hanging stem's over more.
constexpr double kTipInstances = 3;
constexpr double kHungTipInstances = 6;
// How far a leaf droops (its tip toward the ground) and stands out of the wall.
constexpr double kDroop = 0.75;
constexpr double kStandOut = 0.4;
// A stem's width in world units, at its root and its tip.
constexpr Range kStemWidth{0.7, 0.35};
constexpr Range kHungWidth{1.8, 0.9};
constexpr double kNoLength = 1e-9;
constexpr Range kAnyPhase{0.0, 2 * std::numbers::pi};

// Three numbers of `range`, drawn in order.
Vec3 scattered(PythonRandom &pick, Range range) {
  return {drawn(pick, range), drawn(pick, range), drawn(pick, range)};
}

// The step from `a` to `b` as an instance without its leaf.
std::optional<Instance> stepped(const StemPoint &a, const StemPoint &b) {
  const Vec3 along = sub(b.point, a.point);
  const double size = length(along);
  if (size < kNoLength) {
    return std::nullopt;
  }
  Instance out;
  out.origin = a.point;
  out.length = size;
  out.axis = scale(along, 1 / size);
  out.tint = b.color;
  out.hang = {a.hang, b.hang};
  return out;
}

double tapered(Range width, size_t step, size_t last) {
  return width.low +
         (width.high - width.low) * static_cast<double>(step) / static_cast<double>(last);
}

// A leaf's length, `after` instances before its stem's tip.
double leafLength(PythonRandom &pick, Range range, size_t after, double tip) {
  const double young = std::min(1.0, static_cast<double>(after) / tip);
  return drawn(pick, range) * (0.45 + 0.55 * young);
}

} // namespace

double drawn(PythonRandom &pick, Range range) {
  return pick.uniform(range.low, range.high);
}

double eitherSide(PythonRandom &pick) {
  return pick.below(2) == 0 ? -1.0 : 1.0;
}

std::vector<Instance> leavedIvy(std::span<const Stem> stems, PythonRandom &pick) {
  std::vector<Instance> out;
  for (const Stem &whole : stems) {
    double side = eitherSide(pick);
    // The stem's last step may be an instance of its own.
    Stem stem;
    for (size_t at = 0; at < whole.size(); at += kLeafEvery) {
      stem.push_back(whole[at]);
    }
    if ((whole.size() - 1) % kLeafEvery != 0) {
      stem.push_back(whole.back());
    }
    for (size_t k = 0; k + 1 < stem.size(); ++k) {
      const StemPoint &b = stem[k + 1];
      auto step = stepped(stem[k], b);
      if (!step) {
        continue;
      }
      step->stemWidth = tapered(kStemWidth, k, stem.size() - 1);
      step->normal = stem[k].normal;
      side = -side;
      const Vec3 across = unit(cross(b.normal, step->axis));
      const Vec3 down = tangent({0.0, -1.0, 0.0}, b.normal).value_or(step->axis);
      const Vec3 aside = scale(across, side * pick.uniform(0.3, 1.0));
      const Vec3 drooping = scale(down, pick.uniform(0.2, 1.0) * kDroop);
      const Vec3 outward = scale(b.normal, pick.uniform(0.3, 1.0) * kStandOut);
      const Vec3 astray = scattered(pick, {-0.45, 0.45});
      step->tip = unit(add(add(aside, drooping), add(outward, astray)));
      // The blade faces out of the wall, turned about its own midrib a little.
      const Vec3 turned = add(b.normal, scale(across, pick.uniform(-0.4, 0.4)));
      step->facing = tangent(turned, step->tip).value_or(b.normal);
      step->leafLength = leafLength(pick, kIvyLeaf, stem.size() - 1 - k, kTipInstances);
      step->leafWidth = drawn(pick, kLeafWidth);
      step->flutter = pick.uniform(0.5, 1.0);
      step->phase = drawn(pick, kAnyPhase);
      step->light = drawn(pick, kLeafBrightness);
      step->hue = pick.random();
      out.push_back(*step);
    }
  }
  return out;
}

void appendLeavedHanging(std::vector<Instance> &out, const Stem &stem, const HungLook &look,
                         PythonRandom &pick) {
  double side = eitherSide(pick);
  const double hue = drawn(pick, look.hue);
  for (size_t k = 0; k + 1 < stem.size(); ++k) {
    auto step = stepped(stem[k], stem[k + 1]);
    if (!step) {
      continue;
    }
    const Vec3 &axis = step->axis;
    const Vec3 normal = length(stem[k].normal) > kNoLength ? stem[k].normal : Vec3{0.0, 0.0, 1.0};
    step->stemWidth = tapered(kHungWidth, k, std::max<size_t>(1, stem.size() - 2));
    step->normal = normal;
    side = -side;
    const Vec3 across = tangent(cross(normal, axis), axis)
                            .value_or(tangent({1.0, 0.0, 0.0}, axis).value_or(Vec3{0.0, 0.0, 1.0}));
    const Vec3 aside = scale(across, side * pick.uniform(0.5, 1.0));
    const Vec3 drooping{0.0, -pick.uniform(0.3, 0.9), 0.0};
    const Vec3 outward = scale(normal, pick.uniform(0.1, 0.6));
    const Vec3 astray = scattered(pick, {-0.3, 0.3});
    step->tip = unit(add(add(aside, drooping), add(outward, astray)));
    const Vec3 turned = add(normal, scale(across, pick.uniform(-0.5, 0.5)));
    step->facing = tangent(turned, step->tip).value_or(normal);
    step->leafLength = leafLength(pick, look.leafLength, stem.size() - 2 - k, kHungTipInstances);
    step->leafWidth = drawn(pick, kLeafWidth);
    step->flutter = pick.uniform(0.6, 1.0);
    step->phase = drawn(pick, kAnyPhase);
    step->light = drawn(pick, kLeafBrightness);
    step->hue = hue;
    out.push_back(*step);
  }
}

} // namespace z3d::setup::vegetation
