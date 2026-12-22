// The player's saves from the app on its own, for a data folder that starts empty: a launcher's
// (docs/app.md "Started by a launcher").
#pragma once

#include <filesystem>
#include <vector>

namespace z3d::app {

// Gives each game that has no save in `user` a copy of its saves in the first of `others` that has
// some. A save in `user` is never written over and `others` are only read. A copy is made whole
// beside its place and moved in; one that fails throws and leaves nothing.
void copySaves(const std::vector<std::filesystem::path> &others, const std::filesystem::path &user);

} // namespace z3d::app
