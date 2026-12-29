// The name a new file is offered (keyboard_screen.hpp): the first of the hero's that no file of the
// game has yet. A game has three files, so there is always one.
#pragma once

#include <filesystem>
#include <string>

namespace z3d::app {

// `title` is the game's title id as its folder is named, 0004000000033500. Reads the saves the core
// keeps in the user folder as the game last wrote them, and changes nothing.
[[nodiscard]] std::string offeredName(const std::filesystem::path &userDir,
                                      const std::string &title);

} // namespace z3d::app
