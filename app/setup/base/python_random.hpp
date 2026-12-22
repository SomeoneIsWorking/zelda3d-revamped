// Python's random.Random for a string seed, value for value: the sets' plants were
// placed with it, and keep their places.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace z3d::setup {

class PythonRandom {
public:
  explicit PythonRandom(std::string_view seed);

  // In [0, 1), 53 bits of it.
  [[nodiscard]] double random();
  [[nodiscard]] double uniform(double low, double high);
  // In [0, count).
  [[nodiscard]] size_t below(size_t count);
  // An index by weight: `sums` are the weights added up, one after the other.
  [[nodiscard]] size_t weighted(std::span<const double> sums);

private:
  static constexpr size_t kState = 624;
  void seed(std::span<const uint32_t> key);
  [[nodiscard]] uint32_t next();

  std::array<uint32_t, kState> state_{};
  size_t index_ = kState;
};

} // namespace z3d::setup
