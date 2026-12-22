// Reading what the kit's tables have in common.
#pragma once

#include "base/json.hpp"
#include "imaging/image.hpp"

#include <cmath>
#include <string_view>
#include <vector>

namespace z3d::setup {

// The list `key` of a table; nothing in it when the table has none.
[[nodiscard]] inline const json::Array &entries(const json::Value &table, std::string_view key) {
  static const json::Array none;
  const json::Value *found = table.find(key);
  return found == nullptr ? none : json::array(*found);
}

[[nodiscard]] inline std::vector<double> numbers(const json::Value &list) {
  std::vector<double> out;
  for (const json::Value &number : json::array(list)) {
    out.push_back(json::real(number));
  }
  return out;
}

// Halves go to the even neighbour.
[[nodiscard]] inline int whole(double value) {
  return static_cast<int>(std::nearbyint(value));
}

// `[left, top, right, bottom]` in a game's pixels as the box in an image `scale` times larger.
[[nodiscard]] inline Box scaledBox(const json::Value &list, double scale) {
  const std::vector<double> edges = numbers(list);
  return {whole(edges.at(0) * scale), whole(edges.at(1) * scale), whole(edges.at(2) * scale),
          whole(edges.at(3) * scale)};
}

} // namespace z3d::setup
