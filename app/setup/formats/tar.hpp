// .tar archives, plain, .gz or .xz: their files. Links are not made: the sets' mods have none.
#pragma once

#include "base/player_storage.hpp"

#include <filesystem>

namespace z3d::setup::tar {

// The open archive's files written under `target`; throws Unreadable.
void extract(const PlayerFile &archive, const std::filesystem::path &target);

} // namespace z3d::setup::tar
