#include "formats/markup.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <charconv>
#include <optional>
#include <stdexcept>

namespace z3d::setup::markup {
namespace {

constexpr std::string_view kHex = "0123456789abcdefABCDEF";

std::optional<Code> codeAt(std::string_view markup, size_t at, std::string_view separators) {
  if (markup[at] == '\n') {
    return Code{.written = markup.substr(at, 1), .newLine = true, .code = 0, .arguments = {}};
  }
  const std::string_view rest = markup.substr(at);
  if (rest.size() < 4 || rest[0] != '{' ||
      rest.substr(1, 2).find_first_not_of(kHex) != std::string_view::npos) {
    return std::nullopt;
  }
  Code code{.written = {},
            .newLine = false,
            .code = static_cast<uint8_t>(hexValue(rest.substr(1, 2))),
            .arguments = {}};
  size_t end = 3;
  if (rest[end] == ':') {
    ++end;
    while (end < rest.size() && (kHex.find(rest[end]) != std::string_view::npos ||
                                 separators.find(rest[end]) != std::string_view::npos)) {
      ++end;
    }
    code.arguments = rest.substr(4, end - 4);
  }
  if (end == rest.size() || rest[end] != '}') {
    return std::nullopt;
  }
  code.written = rest.substr(0, end + 1);
  return code;
}

} // namespace

void read(std::string_view markup, std::string_view separators,
          const std::function<void(std::string_view)> &text,
          const std::function<void(const Code &)> &code) {
  size_t start = 0;
  size_t at = 0;
  while ((at = markup.find_first_of("{\n", at)) != std::string_view::npos) {
    const auto found = codeAt(markup, at, separators);
    if (!found) {
      ++at;
      continue;
    }
    text(markup.substr(start, at - start));
    code(*found);
    at += found->written.size();
    start = at;
  }
  text(markup.substr(start));
}

std::string_view textAt(View text, size_t at) {
  const View rest = text.subspan(at);
  const auto end = std::find(rest.begin(), rest.end(), kPrefix);
  const std::string_view run(reinterpret_cast<const char *>(rest.data()),
                             static_cast<size_t>(end - rest.begin()));
  // Bytes that are not UTF-8 come back as U+FFFD.
  if (lucent::text::utf16_to_utf8(lucent::text::utf8_to_utf16(run)) != run) {
    throw std::runtime_error("a message's text is not UTF-8");
  }
  return run;
}

void wrongCount(const Code &code, size_t wanted, const char *unit) {
  throw std::runtime_error(std::string(code.written) + ": its code takes " +
                           std::to_string(wanted) + " " + unit);
}

uint32_t hexValue(std::string_view digits) {
  uint32_t value = 0;
  const auto [end, error] =
      std::from_chars(digits.data(), digits.data() + digits.size(), value, 16);
  if (error != std::errc() || end != digits.data() + digits.size()) {
    throw std::runtime_error("not a hex number: " + std::string(digits));
  }
  return value;
}

} // namespace z3d::setup::markup
