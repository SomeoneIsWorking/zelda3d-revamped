// An optional's value where something before it has made sure there is one.
#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace z3d::setup {

// Throws for none, naming `what` is missing.
template <typename T> [[nodiscard]] T present(std::optional<T> value, std::string_view what) {
  if (!value) {
    throw std::logic_error("there is no " + std::string(what));
  }
  return *std::move(value);
}

} // namespace z3d::setup
