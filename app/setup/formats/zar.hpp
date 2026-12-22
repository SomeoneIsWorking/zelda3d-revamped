// ZAR archives (OoT3D's actor files): a file by the name it was packed from, and one replaced.
#pragma once

#include "base/bytes.hpp"

#include <string_view>

namespace z3d::setup::zar {

[[nodiscard]] Bytes read(View data, std::string_view name);
// The archive with one file's contents replaced, the files after it moved.
[[nodiscard]] Bytes replaced(View data, std::string_view name, View contents);

} // namespace z3d::setup::zar
