// A dump of one of our games, read and known to be the one its set is made from.
#pragma once

#include "base/bytes.hpp"
#include "formats/ctr.hpp"
#include "install/game_set.hpp"

#include <filesystem>

namespace z3d::setup {

struct Dump {
  ctr::Ncch game;
  Bytes code;
};

// Refused when `file` holds another game, another version of it, or no game this app reads.
[[nodiscard]] Dump readDump(const GameSet &set, const std::filesystem::path &file);

} // namespace z3d::setup
