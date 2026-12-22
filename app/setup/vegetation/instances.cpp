#include "vegetation/instances.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <numeric>
#include <stdexcept>

namespace z3d::setup::vegetation {
namespace {

// A table's cell side, in world units.
constexpr double kCell = 128.0;
constexpr size_t kInstanceSize = 40;
// What each scaled byte's 1 stands for.
constexpr double kStemWidthScale = 2.0;
constexpr double kLeafLengthScale = 16.0;
constexpr double kLeafWidthScale = 2.0;
constexpr double kLightScale = 2.0;
constexpr double kTintScale = 2.0;

void appendSigned(Bytes &out, double value) {
  append(out, static_cast<int8_t>(std::clamp(roundEven(value * 127), -127.0, 127.0)));
}

void appendSigned(Bytes &out, const Vec3 &direction, double value) {
  for (const double part : direction) {
    appendSigned(out, part);
  }
  appendSigned(out, value);
}

void appendUnsigned(Bytes &out, double value) {
  append(out, static_cast<uint8_t>(std::clamp(roundEven(value * 255), 0.0, 255.0)));
}

void appendInstance(Bytes &out, const Instance &step) {
  for (const double part : step.origin) {
    append(out, static_cast<float>(part));
  }
  append(out, static_cast<float>(step.length));
  appendSigned(out, step.axis, step.stemWidth / kStemWidthScale);
  appendSigned(out, step.normal, step.leafLength / kLeafLengthScale);
  appendSigned(out, step.tip, step.leafWidth / kLeafWidthScale);
  appendSigned(out, step.facing, step.flutter);
  for (const double part : step.tint) {
    appendUnsigned(out, part / kTintScale);
  }
  appendUnsigned(out, step.phase / (2 * std::numbers::pi));
  appendUnsigned(out, step.hang[0]);
  appendUnsigned(out, step.hang[1]);
  appendUnsigned(out, step.light / kLightScale);
  appendUnsigned(out, step.hue);
}

} // namespace

std::optional<Vec3> tangent(const Vec3 &v, const Vec3 &normal) {
  constexpr double kNone = 1e-9;
  const Vec3 across = sub(v, scale(normal, dot(v, normal)));
  const double size = length(across);
  if (size > kNone) {
    return scale(across, 1.0 / size);
  }
  return std::nullopt;
}

Bytes instanceTable(std::span<const Instance> instances) {
  if (instances.empty()) {
    throw std::invalid_argument("a scene's table wants a plant");
  }
  const auto extent = [&](size_t axis) {
    const auto [low, high] = std::ranges::minmax_element(instances, {}, [&](const Instance &step) {
      return step.origin[axis];
    });
    return Vec2{low->origin[axis], high->origin[axis]};
  };
  const Vec2 x = extent(0);
  const Vec2 z = extent(2);
  const auto place = [](double value, double low) {
    return static_cast<size_t>(std::floor((value - low) / kCell));
  };
  const size_t columns = place(x[1], x[0]) + 1;
  const size_t rows = place(z[1], z[0]) + 1;
  if (columns > UINT16_MAX || rows > UINT16_MAX) {
    throw std::runtime_error("a scene's plants spread past the table's cells");
  }

  std::vector<size_t> cells;
  cells.reserve(instances.size());
  for (const Instance &step : instances) {
    cells.push_back(place(step.origin[2], z[0]) * columns + place(step.origin[0], x[0]));
  }
  std::vector<uint32_t> starts(columns * rows + 1);
  for (const size_t cell : cells) {
    ++starts[cell + 1];
  }
  std::partial_sum(starts.begin(), starts.end(), starts.begin());
  std::vector<size_t> order(instances.size());
  std::iota(order.begin(), order.end(), size_t{0});
  std::ranges::stable_sort(order, {}, [&](size_t index) {
    return cells[index];
  });

  Bytes out;
  out.reserve(20 + starts.size() * sizeof(uint32_t) + instances.size() * kInstanceSize);
  append(out, static_cast<uint32_t>(instances.size()));
  append(out, static_cast<uint16_t>(columns));
  append(out, static_cast<uint16_t>(rows));
  append(out, static_cast<float>(x[0]));
  append(out, static_cast<float>(z[0]));
  append(out, static_cast<float>(kCell));
  for (const uint32_t start : starts) {
    append(out, start);
  }
  for (const size_t index : order) {
    appendInstance(out, instances[index]);
  }
  return out;
}

} // namespace z3d::setup::vegetation
