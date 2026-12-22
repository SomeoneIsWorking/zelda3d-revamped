#include "formats/cityhash.hpp"

#include <bit>
#include <utility>

namespace z3d::setup {
namespace {

constexpr uint64_t k0 = 0xC3A5C85C97CB3127;
constexpr uint64_t k1 = 0xB492B66FBE98F273;
constexpr uint64_t k2 = 0x9AE16A3B2F90404F;
constexpr uint64_t kMul = 0x9DDFEA08EB382D69;

uint64_t word(View data, size_t at) {
  return read<uint64_t>(data, at);
}

uint64_t mixed(uint64_t value) {
  return value ^ (value >> 47U);
}

uint64_t swapped(uint64_t value) {
  auto bytes = std::bit_cast<std::array<uint8_t, 8>>(value);
  for (size_t i = 0; i < 4; ++i) {
    std::swap(bytes[i], bytes[7 - i]);
  }
  return std::bit_cast<uint64_t>(bytes);
}

uint64_t hash16(uint64_t u, uint64_t v, uint64_t mul = kMul) {
  const uint64_t a = mixed((u ^ v) * mul);
  return mixed((v ^ a) * mul) * mul;
}

uint64_t upTo16(View s) {
  const uint64_t n = s.size();
  const uint64_t mul = k2 + n * 2;
  if (n >= 8) {
    const uint64_t a = word(s, 0) + k2;
    const uint64_t b = word(s, n - 8);
    return hash16(std::rotr(b, 37) * mul + a, (std::rotr(a, 25) + b) * mul, mul);
  }
  if (n >= 4) {
    return hash16(n + (uint64_t{read<uint32_t>(s, 0)} << 3U), read<uint32_t>(s, n - 4), mul);
  }
  if (n > 0) {
    const uint64_t y = s[0] + (uint64_t{s[n / 2]} << 8U);
    const uint64_t z = n + (uint64_t{s[n - 1]} << 2U);
    return mixed(y * k2 ^ z * k0) * k2;
  }
  return k2;
}

uint64_t upTo32(View s) {
  const uint64_t n = s.size();
  const uint64_t mul = k2 + n * 2;
  const uint64_t a = word(s, 0) * k1;
  const uint64_t b = word(s, 8);
  const uint64_t c = word(s, n - 8) * mul;
  const uint64_t d = word(s, n - 16) * k2;
  return hash16(std::rotr(a + b, 43) + std::rotr(c, 30) + d, a + std::rotr(b + k2, 18) + c, mul);
}

uint64_t upTo64(View s) {
  const uint64_t n = s.size();
  const uint64_t mul = k2 + n * 2;
  uint64_t a = word(s, 0) * k2;
  uint64_t b = word(s, 8);
  const uint64_t c = word(s, n - 24);
  const uint64_t d = word(s, n - 32);
  const uint64_t e = word(s, 16) * k2;
  const uint64_t f = word(s, 24) * 9;
  const uint64_t g = word(s, n - 8);
  const uint64_t h = word(s, n - 16) * mul;
  const uint64_t u = std::rotr(a + g, 43) + (std::rotr(b, 30) + c) * 9;
  const uint64_t v = ((a + g) ^ d) + f + 1;
  const uint64_t w = swapped((u + v) * mul) + h;
  const uint64_t x = std::rotr(e + f, 42) + c;
  const uint64_t y = (swapped((v + w) * mul) + g) * mul;
  const uint64_t z = e + f + c;
  a = swapped((x + z) * mul + y) + b;
  b = mixed((z + a) * mul + d + h) * mul;
  return b + x;
}

using Pair = std::pair<uint64_t, uint64_t>;

Pair weak32(View s, size_t at, uint64_t a, uint64_t b) {
  const auto [w, x, y, z] = read<std::array<uint64_t, 4>>(s, at);
  a += w;
  b = std::rotr(b + a + z, 21);
  const uint64_t c = a;
  a += x + y;
  b += std::rotr(a, 44);
  return {a + z, b + c};
}

} // namespace

uint64_t cityHash64(View s) {
  const size_t n = s.size();
  if (n <= 16) {
    return upTo16(s);
  }
  if (n <= 32) {
    return upTo32(s);
  }
  if (n <= 64) {
    return upTo64(s);
  }
  uint64_t x = word(s, n - 40);
  uint64_t y = word(s, n - 16) + word(s, n - 56);
  uint64_t z = hash16(word(s, n - 48) + n, word(s, n - 24));
  Pair v = weak32(s, n - 64, n, z);
  Pair w = weak32(s, n - 32, y + k1, x);
  x = x * k1 + word(s, 0);
  for (size_t at = 0; at < (n - 1) / 64 * 64; at += 64) {
    x = std::rotr(x + y + v.first + word(s, at + 8), 37) * k1;
    y = std::rotr(y + v.second + word(s, at + 48), 42) * k1;
    x ^= w.second;
    y += v.first + word(s, at + 40);
    z = std::rotr(z + w.first, 33) * k1;
    v = weak32(s, at, v.second * k1, x + w.first);
    w = weak32(s, at + 32, z + w.second, y + word(s, at + 16));
    std::swap(z, x);
  }
  return hash16(hash16(v.first, w.first) + mixed(y) * k1 + z, hash16(v.second, w.second) + x);
}

} // namespace z3d::setup
