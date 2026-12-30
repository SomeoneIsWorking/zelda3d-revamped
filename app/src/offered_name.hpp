// The name a new file of MM3D is offered (name_keyboard.hpp): the first of the hero's that none of
// its three files has yet, so there is always one. OoT3D's patch offers its own
// (patch/oot3d/new_name.cpp).
#pragma once

#include <filesystem>
#include <string>

namespace z3d::app {

// `title` is the game's title id as its folder is named, 0004000000033500. Reads the saves the core
// keeps in the user folder as the game last wrote them, and changes nothing.
[[nodiscard]] std::string offeredName(const std::filesystem::path &userDir,
                                      const std::string &title);

} // namespace z3d::app
