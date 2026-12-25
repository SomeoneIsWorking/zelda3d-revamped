// The names in a .zip, read from its directory alone.
#pragma once

#include "base/player_storage.hpp"

#include <string>
#include <vector>

namespace z3d::setup {

// Throws Unreadable for a file that is no .zip or is cut short.
[[nodiscard]] std::vector<std::string> zipNames(const PlayerFile &archive);

} // namespace z3d::setup
