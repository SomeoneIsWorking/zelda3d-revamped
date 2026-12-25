// .tar archives, plain, .gz or .xz: their files. Links are not made: the sets' mods have none.
#pragma once

#include "base/player_storage.hpp"

#include <filesystem>
#include <functional>
#include <string_view>

namespace z3d::setup::tar {

// Whether a file has a name `wanted` takes; none past the first 256 MB counts, since a packed
// archive is unpacked to be looked through. Throws Unreadable.
[[nodiscard]] bool holds(const PlayerFile &archive,
                         const std::function<bool(std::string_view name)> &wanted);

// The open archive's files written under `target`; throws Unreadable.
void extract(const PlayerFile &archive, const std::filesystem::path &target);

} // namespace z3d::setup::tar
