// The name a new file is offered (keyboard_screen.hpp): the first of the hero's that no file of the
// game has yet. Three files are listed together, so
// there is always one.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace z3d::app {

// `title` is the game's title id as its folder is named, 0004000000033500. Reads the saves the core
// keeps in the user folder as the game last wrote them, and changes nothing. Of those, the three
// files from `firstFile` on are the ones listed with the new one: OoT3D's other three are Master
// Quest's.
[[nodiscard]] std::string offeredName(const std::filesystem::path &userDir,
                                      const std::string &title, uint32_t firstFile);

} // namespace z3d::app
