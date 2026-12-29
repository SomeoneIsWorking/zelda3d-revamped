// The game's files as a set starts from them: a base mod's copy where it replaces one.
#pragma once

#include "base/bytes.hpp"
#include "formats/ctr.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace z3d::setup {

class GameFiles {
public:
  // `mod` is the base mod's romfs folder; none without a base mod, or for one of code alone.
  GameFiles(ctr::Romfs game, std::optional<std::filesystem::path> mod);

  [[nodiscard]] const ctr::Romfs &game() const {
    return game_;
  }
  // The base mod's folder of replaced files.
  [[nodiscard]] const std::optional<std::filesystem::path> &mod() const {
    return mod_;
  }
  [[nodiscard]] bool replaced(const std::string &path) const;
  // A file as stored, and with its LzS wrapper off.
  [[nodiscard]] Bytes stored(const std::string &path) const;
  [[nodiscard]] Bytes read(const std::string &path) const;

  struct Scenes {
    // Unpacked, by path: every room file, and the scene file of each.
    Files rooms;
    Files scenes;
  };
  [[nodiscard]] Scenes scenes() const;

private:
  ctr::Romfs game_;
  std::optional<std::filesystem::path> mod_;
};

} // namespace z3d::setup
