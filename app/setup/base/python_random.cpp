#include "base/python_random.hpp"

#include <lucent/content.h>

#include <algorithm>
#include <bit>
#include <stdexcept>
#include <vector>

namespace z3d::setup {
namespace {

constexpr size_t kShift = 397;
constexpr uint32_t kUpper = 0x80000000U;
constexpr uint32_t kLower = 0x7FFFFFFFU;
constexpr uint32_t kTwist = 0x9908B0DFU;

} // namespace

PythonRandom::PythonRandom(std::string_view seed) {
  // The seed's bytes with their SHA-512 behind them, as one big-endian number in 32-bit words from
  // its low end.
  const auto text = std::as_bytes(std::span(seed));
  std::vector<std::byte> number(text.begin(), text.end());
  const auto digest = lucent::content::sha512(text);
  const auto more = std::as_bytes(std::span(digest));
  number.insert(number.end(), more.begin(), more.end());
  std::vector<uint32_t> key((number.size() + 3) / 4);
  for (size_t i = 0; i < number.size(); ++i) {
    const auto byte = static_cast<uint32_t>(number[number.size() - 1 - i]);
    key[i / 4] |= byte << (8U * (i % 4));
  }
  while (key.size() > 1 && key.back() == 0) {
    key.pop_back();
  }
  this->seed(key);
}

PythonRandom::PythonRandom(uint32_t seed) {
  this->seed(std::span(&seed, 1));
}

void PythonRandom::seed(std::span<const uint32_t> key) {
  state_[0] = 19650218U;
  for (size_t i = 1; i < kState; ++i) {
    state_[i] = 1812433253U * (state_[i - 1] ^ (state_[i - 1] >> 30U)) + static_cast<uint32_t>(i);
  }
  size_t i = 1;
  size_t j = 0;
  const auto wrap = [&] {
    if (++i >= kState) {
      state_[0] = state_[kState - 1];
      i = 1;
    }
  };
  for (size_t k = std::max(kState, key.size()); k != 0; --k) {
    state_[i] = (state_[i] ^ ((state_[i - 1] ^ (state_[i - 1] >> 30U)) * 1664525U)) + key[j] +
                static_cast<uint32_t>(j);
    wrap();
    j = (j + 1) % key.size();
  }
  for (size_t k = kState - 1; k != 0; --k) {
    state_[i] = (state_[i] ^ ((state_[i - 1] ^ (state_[i - 1] >> 30U)) * 1566083941U)) -
                static_cast<uint32_t>(i);
    wrap();
  }
  state_[0] = kUpper;
  index_ = kState;
}

uint32_t PythonRandom::next() {
  if (index_ >= kState) {
    for (size_t i = 0; i < kState; ++i) {
      const uint32_t joined = (state_[i] & kUpper) | (state_[(i + 1) % kState] & kLower);
      state_[i] =
          state_[(i + kShift) % kState] ^ (joined >> 1U) ^ ((joined & 1U) != 0 ? kTwist : 0U);
    }
    index_ = 0;
  }
  uint32_t value = state_[index_++];
  value ^= value >> 11U;
  value ^= (value << 7U) & 0x9D2C5680U;
  value ^= (value << 15U) & 0xEFC60000U;
  return value ^ (value >> 18U);
}

double PythonRandom::random() {
  const uint32_t high = next() >> 5U;
  const uint32_t low = next() >> 6U;
  return (high * 67108864.0 + low) * (1.0 / 9007199254740992.0);
}

double PythonRandom::uniform(double low, double high) {
  return low + (high - low) * random();
}

size_t PythonRandom::below(size_t count) {
  // randrange's: as many bits as the count has, drawn again while they are past it.
  const auto bits = static_cast<uint32_t>(std::bit_width(count));
  if (bits == 0 || bits > 32) {
    throw std::invalid_argument("PythonRandom::below wants 1 to 2^32 - 1");
  }
  size_t value = next() >> (32U - bits);
  while (value >= count) {
    value = next() >> (32U - bits);
  }
  return value;
}

int PythonRandom::between(int low, int high) {
  return low + static_cast<int>(below(static_cast<size_t>(high - low) + 1));
}

size_t PythonRandom::weighted(std::span<const double> sums) {
  if (sums.empty()) {
    throw std::invalid_argument("PythonRandom::weighted wants a weight");
  }
  const double drawn = random() * sums.back();
  const auto last = sums.end() - 1;
  return static_cast<size_t>(std::upper_bound(sums.begin(), last, drawn) - sums.begin());
}

} // namespace z3d::setup
