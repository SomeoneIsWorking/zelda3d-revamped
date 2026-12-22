// Vectors and sums whose last bits are the reference's: a plant's growth and a flight's cuts branch
// on them.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cfloat>
#include <initializer_list>
#include <stdexcept>
#include <vector>

namespace z3d::setup {

using Vec2 = std::array<double, 2>;
using Vec3 = std::array<double, 3>;

// Python's sum() of floats, which carries what each addition rounds off (Neumaier).
class Sum {
public:
  void add(double value) {
    const double total = high_ + value;
    low_ +=
        std::fabs(high_) >= std::fabs(value) ? (high_ - total) + value : (value - total) + high_;
    high_ = total;
  }
  [[nodiscard]] double value() const {
    return low_ != 0.0 && std::isfinite(low_) ? high_ + low_ : high_;
  }

private:
  double high_ = 0.0;
  double low_ = 0.0;
};

inline double sum(std::initializer_list<double> values) {
  Sum total;
  for (const double value : values) {
    total.add(value);
  }
  return total.value();
}

// Python's math.hypot(), which is nearer than the C library's and so not always the same.
inline double hypot(std::initializer_list<double> values) {
  double most = 0.0;
  for (const double value : values) {
    most = std::fmax(most, std::fabs(value));
  }
  if (most == 0.0 || !std::isfinite(most) || values.size() < 2) {
    return most;
  }
  if (most < DBL_MIN) {
    throw std::range_error("a length below what a double holds whole");
  }
  int exponent = 0;
  (void)std::frexp(most, &exponent);
  const double scale = std::ldexp(1.0, -exponent);
  // The squares' sum, begun at 1 so that each addition is the larger one's; what the products and
  // the additions round off is added up beside it.
  double total = 1.0;
  double products = 0.0;
  double additions = 0.0;
  const auto square = [&](double a, double b) {
    const double product = a * b;
    const double before = total;
    total = before + product;
    products += std::fma(a, b, -product);
    additions += (before - total) + product;
  };
  for (const double value : values) {
    square(value * scale, value * scale);
  }
  double length = std::sqrt(total - 1.0 + (products + additions));
  square(-length, length);
  length += (total - 1.0 + (products + additions)) / (2.0 * length);
  return length / scale;
}

// The middle value, or the mean of the middle two; throws for none.
inline double median(std::vector<double> values) {
  std::ranges::sort(values);
  const size_t half = values.size() / 2;
  return values.size() % 2 == 1 ? values.at(half) : (values.at(half - 1) + values.at(half)) / 2;
}

// Python's round(): a half goes to the even neighbour.
inline double roundEven(double value) {
  const double down = std::floor(value);
  const double over = value - down;
  if (over != 0.5) {
    return over < 0.5 ? down : down + 1.0;
  }
  return std::fmod(down, 2.0) == 0.0 ? down : down + 1.0;
}

inline Vec3 sub(const Vec3 &a, const Vec3 &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

inline Vec3 add(const Vec3 &a, const Vec3 &b) {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

inline Vec3 scale(const Vec3 &a, double by) {
  return {a[0] * by, a[1] * by, a[2] * by};
}

inline double dot(const Vec3 &a, const Vec3 &b) {
  return sum({a[0] * b[0], a[1] * b[1], a[2] * b[2]});
}

inline double length(const Vec3 &a) {
  return std::sqrt(dot(a, a));
}

inline Vec3 cross(const Vec3 &a, const Vec3 &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// `a` one long; up when it has no length.
inline Vec3 unit(const Vec3 &a) {
  constexpr double kNone = 1e-9;
  const double size = length(a);
  return size > kNone ? Vec3{a[0] / size, a[1] / size, a[2] / size} : Vec3{0.0, 1.0, 0.0};
}

} // namespace z3d::setup
