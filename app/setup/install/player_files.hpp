// The player's folders, kept in their user folder's folders.json, and the dumps in one of them or
// handed over one by one.
#pragma once

#include "base/kit.hpp"
#include "base/player_tree.hpp"
#include "install/game_set.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace z3d::setup {

// Dumps by their game's title.
using Dumps = std::map<std::string, std::filesystem::path>;

// The dumps of the games we have sets for in `folder` and the folders in it, but not in `except`,
// the app's data; of several of a game one its set can be made from, the least deep. It may take a
// while, and ends with Abandoned when the app is leaving.
[[nodiscard]] Dumps dumpsIn(const Kit &kit, const std::filesystem::path &folder,
                            const std::filesystem::path &except, Depth depth = Depth::Whole);

class PlayerFiles {
public:
  // `user` is the app's user folder.
  PlayerFiles(const Kit &kit, std::filesystem::path user);

  [[nodiscard]] const Kit &kit() const {
    return kit_;
  }
  // The player's one folder, for dumps and mods alike; empty until it is set.
  [[nodiscard]] const std::filesystem::path &roms() const {
    return roms_;
  }
  // A second one for mods, for who keeps them apart; empty without.
  [[nodiscard]] const std::filesystem::path &mods() const {
    return mods_;
  }
  // Both, where they are set: where mods are looked for.
  [[nodiscard]] std::vector<std::filesystem::path> folders() const;
  [[nodiscard]] const Dumps &dumps() const {
    return dumps_;
  }
  // Keeps the folder, whose dumps dumpsIn found, and the dumps known from another folder that it
  // has not. One without any holds mods, when dumps are known; else it is Refused. Looked for one
  // game's dump, the folder is Refused when that and every other game not known are missing.
  void takeFolder(const std::filesystem::path &folder, Dumps found,
                  const GameName *wanted = nullptr);
  // Looks for its dumps too, and refuses a folder without one.
  void takeRoms(const std::filesystem::path &folder);
  void takeMods(const std::filesystem::path &folder);
  // Keeps the file as the dump of that game, wherever it lies, until another folder is taken; one
  // that is not the dump its set is made from is Refused.
  void takeDump(const GameName &game, const std::filesystem::path &file);

private:
  void takeDumps(const std::filesystem::path &folder, Dumps found);
  void keep() const;

  const Kit &kit_;
  std::filesystem::path user_;
  std::filesystem::path roms_;
  std::filesystem::path mods_;
  // Those of roms_, kept so that a start does not look through it again.
  Dumps found_;
  // The dumps handed over; dumps_ holds them too.
  Dumps handed_;
  Dumps dumps_;
};

} // namespace z3d::setup
