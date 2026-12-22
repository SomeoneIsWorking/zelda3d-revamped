// .tar archives, plain, .gz or .xz: their files. Links are not made: the sets' mods have none.
#pragma once

#include <filesystem>

namespace z3d::setup::tar {

// The archive's files written under `target`; throws Unreadable.
void extract(const std::filesystem::path &archive, const std::filesystem::path &target);

} // namespace z3d::setup::tar
