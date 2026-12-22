// The game's files as the art and text are made from them.
#pragma once

#include "base/bytes.hpp"

#include <functional>
#include <string>
#include <string_view>

namespace z3d::setup {

// A file of the game by its path, as the set has it.
using ReadGame = std::function<Bytes(std::string_view)>;

// Takes a PNG as it is made, by its name; called from any thread.
using PutImage = std::function<void(const std::string &name, const Bytes &png)>;

// The game file a texture path is in: itself, or the GAR archive of `<archive>.gar/<file>`.
[[nodiscard]] std::string containerOf(std::string_view texture);
// The texture's own file, loose or inside its archive.
[[nodiscard]] Bytes textureFile(const ReadGame &read, std::string_view texture);

} // namespace z3d::setup
