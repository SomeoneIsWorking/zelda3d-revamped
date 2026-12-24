// The achievements of the games the app can play now, each from its z3d-options.json
// (patch/<game>/achievements.toml), and what the player has earned of them, kept in
// <user>/achievements/<game>.json for all of a game's files together. openSU shows them too: it
// names a file in OPENSU_ACHIEVEMENTS_FILE, which the book writes whole at the start and at each
// one earned (docs/app.md "Achievements").
#pragma once

#include "guest_value.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace z3d::app {

struct Achievement {
  std::string id;
  std::string title;
  std::string text;
  // The game's art for it: a name in its set's icons.
  std::string art;
  // Its title and text are not told before it is earned.
  bool secret = false;
  std::vector<GuestCondition> when;
};

struct Earned {
  // Seconds since 1970; 0 for one a loaded file already had.
  int64_t at = 0;
  // The Debug menu had been used since the game was started.
  bool casual = false;
};

class AchievementBook {
public:
  struct Source {
    // The z3d-options.json its list is read from.
    std::filesystem::path manifest;
    // The game's set in the user folder, whose icons are the art; not there until it is set up.
    std::filesystem::path set;
  };
  struct Files {
    // Where what was earned is kept.
    std::filesystem::path kept;
    // openSU's file; empty when it did not start the app.
    std::filesystem::path openSu;
  };
  struct Game {
    std::string name;
    std::filesystem::path icons;
    // A file is loaded and the game in play while these hold.
    std::vector<GuestCondition> playing;
    std::vector<Achievement> list;
    // By id; one no longer in the list stays.
    std::map<std::string, Earned> earned;
  };

  AchievementBook(const std::vector<Source> &sources, Files files);

  // The game of that set; none when it has no achievements.
  [[nodiscard]] const Game *game(const std::filesystem::path &set) const;
  // The game of that name (setup::kGames), as above.
  [[nodiscard]] const Game *named(const std::string &name) const;
  // Keeps one earned; true when it was not earned in play before. One had earlier can still be
  // earned, and a casual one without the Debug menu.
  bool keep(const Game &game, const Achievement &achievement, Earned earned);
  // Whether whoever started the app tells the player of one earned.
  [[nodiscard]] bool toldElsewhere() const {
    return !files_.openSu.empty();
  }

private:
  void load(Game &game) const;
  void save(const Game &game) const;
  void writeOpenSu() const;

  Files files_;
  // By its set's folder.
  std::map<std::filesystem::path, Game> games_;
  // The sets in the order given, which is the order openSU shows.
  std::vector<std::filesystem::path> order_;
};

} // namespace z3d::app
