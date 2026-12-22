// The player's folders, kept in their user folder's folders.json, and the dumps in one of them or
// handed over one by one.
#pragma once

#include "base/kit.hpp"
#include "install/game_set.hpp"

#include <filesystem>
#include <map>
#include <string>

namespace z3d::setup {

// The dumps in `folder` of the games we have sets for, by title; nothing for a folder without one.
[[nodiscard]] std::map<std::string, std::filesystem::path>
dumpsIn(const Kit &kit, const std::filesystem::path &folder);

class PlayerFiles {
public:
  // `user` is the app's user folder.
  PlayerFiles(const Kit &kit, std::filesystem::path user);

  [[nodiscard]] const Kit &kit() const {
    return kit_;
  }
  // The folder of the player's dumps; empty until it is set.
  [[nodiscard]] const std::filesystem::path &roms() const {
    return roms_;
  }
  // The folder of their mod downloads, which they need not have set.
  [[nodiscard]] const std::filesystem::path &mods() const {
    return mods_;
  }
  [[nodiscard]] const std::map<std::string, std::filesystem::path> &dumps() const {
    return dumps_;
  }
  // Each keeps the folder; one without a dump of ours is Refused.
  void takeRoms(const std::filesystem::path &folder);
  void takeMods(const std::filesystem::path &folder);
  // Keeps the file as the dump of that game, wherever it lies, until another folder is taken; one
  // that is not the dump its set is made from is Refused.
  void takeDump(const GameName &game, const std::filesystem::path &file);

private:
  void keep() const;

  const Kit &kit_;
  std::filesystem::path user_;
  std::filesystem::path roms_;
  std::filesystem::path mods_;
  // The dumps handed over, by title; dumps_ holds them too.
  std::map<std::string, std::filesystem::path> handed_;
  std::map<std::string, std::filesystem::path> dumps_;
};

} // namespace z3d::setup
