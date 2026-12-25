// The files of a folder the player chose, which may be a whole drive's: only so deep, without
// hidden folders, and past what cannot be read.
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace z3d::setup {

enum class Depth : uint8_t { Whole, FolderAlone };

// Every file under `folder`, or in it alone, sorted; none when there is no such folder. A folder
// met on the way that is `except`, the app's data, is left out, and so is a linked one. Ends with
// Abandoned when the app is leaving.
[[nodiscard]] std::vector<std::filesystem::path> playerTree(const std::filesystem::path &folder,
                                                            const std::filesystem::path &except,
                                                            Depth depth = Depth::Whole);

} // namespace z3d::setup
