// The language the player's games speak: the emulated console's system language, by which a USA
// dump picks its texts and we our menus' words. One choice for every game, kept in a JSON file of
// its own ({"language": "es"}); until the player chooses, the computer's own language where the
// games have it, else English. A game reads it as it boots: one being played boots again out of sight
// (kept_play.hpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace z3d::app {

class Language {
public:
  explicit Language(std::filesystem::path stored);

  // In itself: "Español".
  [[nodiscard]] std::string_view name() const;
  // The system's number of it (the core's Service::CFG::SystemLanguage).
  [[nodiscard]] uint8_t system() const;
  // The next one, or the one before for -1, round from either end; saved.
  void step(int direction);

private:
  std::filesystem::path stored_;
  size_t chosen_ = 0;
};

} // namespace z3d::app
