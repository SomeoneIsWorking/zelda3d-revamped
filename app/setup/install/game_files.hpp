// The game's files as a set starts from them.
#pragma once

#include "base/bytes.hpp"
#include "formats/ctr.hpp"

#include <string>

namespace z3d::setup {

class GameFiles {
public:
  explicit GameFiles(ctr::Romfs game);

  [[nodiscard]] const ctr::Romfs &game() const {
    return game_;
  }
  // A file with its LzS wrapper off.
  [[nodiscard]] Bytes read(const std::string &path) const;

  struct Scenes {
    // Unpacked, by path: every room file, and the scene file of each.
    Files rooms;
    Files scenes;
  };
  [[nodiscard]] Scenes scenes() const;

private:
  ctr::Romfs game_;
};

} // namespace z3d::setup
