// What the markup of both games' messages shares: `{XX}` or `{XX:<arguments>}` for a control code,
// a newline for a line break, UTF-8 text between them.
#pragma once

#include "base/bytes.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace z3d::setup::markup {

struct Code {
  // As written, for an error's words.
  std::string_view written;
  bool newLine = false;
  uint8_t code = 0;
  std::string_view arguments;
};

// The markup's pieces in their order: `text` with what is between the codes, `code` with each code.
// Arguments are hex digits and `separators`; braces around anything else are text.
void read(std::string_view markup, std::string_view separators,
          const std::function<void(std::string_view)> &text,
          const std::function<void(const Code &)> &code);

// The text's bytes from `at` up to the next control code's prefix or the end; throws for bytes that
// are not UTF-8.
[[nodiscard]] std::string_view textAt(View text, size_t at);

// Throws that `written` does not have the `wanted` arguments its code takes.
[[noreturn]] void wrongCount(const Code &code, size_t wanted, const char *unit);

// The value of hex digits.
[[nodiscard]] uint32_t hexValue(std::string_view digits);

// What starts a control code in both games' text.
inline constexpr uint8_t kPrefix = 0x7F;

} // namespace z3d::setup::markup
