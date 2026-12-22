// SHA-256 as the sets write it: lower-case hex.
#pragma once

#include "base/bytes.hpp"

#include <filesystem>
#include <string>

namespace z3d::setup {

[[nodiscard]] std::string sha256(View data);
[[nodiscard]] std::string sha256File(const std::filesystem::path &path);

} // namespace z3d::setup
