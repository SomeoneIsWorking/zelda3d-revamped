// Bytes of the games' files and little-endian values in them.
#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace z3d::setup {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;
// Files by their path in the game or the pack, in path order.
using Files = std::map<std::string, Bytes>;

static_assert(std::endian::native == std::endian::little);

// `size` bytes from `at`; throws for a read past the end.
inline View slice(View data, size_t at, size_t size) {
  if (at > data.size() || size > data.size() - at) {
    throw std::runtime_error("read of " + std::to_string(size) + " bytes at " + std::to_string(at) +
                             " past the end of " + std::to_string(data.size()));
  }
  return data.subspan(at, size);
}

template <typename T> [[nodiscard]] T read(View data, size_t at) {
  static_assert(std::is_trivially_copyable_v<T>);
  T value{};
  std::memcpy(&value, slice(data, at, sizeof(T)).data(), sizeof(T));
  return value;
}

template <typename T> void write(Bytes &data, size_t at, const T &value) {
  static_assert(std::is_trivially_copyable_v<T>);
  (void)slice(data, at, sizeof(T));
  std::memcpy(data.data() + at, &value, sizeof(T));
}

template <typename T> void append(Bytes &data, const T &value) {
  static_assert(std::is_trivially_copyable_v<T>);
  const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(value);
  data.insert(data.end(), bytes.begin(), bytes.end());
}

inline void extend(Bytes &data, View more) {
  data.insert(data.end(), more.begin(), more.end());
}

// Zeros up to the next multiple of `align`.
inline void pad(Bytes &data, size_t align) {
  data.resize((data.size() + align - 1) / align * align);
}

} // namespace z3d::setup
