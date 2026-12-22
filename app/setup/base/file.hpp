// Whole files read and written.
#pragma once

#include "base/bytes.hpp"

#include <filesystem>

namespace z3d::setup {

[[nodiscard]] Bytes readFile(const std::filesystem::path &path);
// Makes the folders it lies in.
void writeFile(const std::filesystem::path &path, View data);

} // namespace z3d::setup
