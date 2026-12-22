// A path from UTF-8 text, "/" between its parts (std::filesystem takes a std::string for the ANSI
// code page's on Windows); lucent::text::utf8 is the way back.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace z3d::setup {

[[nodiscard]] inline std::filesystem::path utf8Path(std::string_view text) {
  return std::u8string(text.begin(), text.end());
}

} // namespace z3d::setup
