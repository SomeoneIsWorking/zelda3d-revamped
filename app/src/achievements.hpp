// The achievements of a game (docs/plans/0109-achievements.md): a list in its z3d-options.json
// (from patch/<game>/achievements.toml), each with conditions on the game's own memory. One is
// earned when its conditions turn true in play. What a loaded file already has is kept as had
// earlier, with no time. Kept for all of a game's files together.
#pragma once

#include "emulator.hpp"
#include "guest_value.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace z3d::app {

class DebugTools;

class Achievements {
public:
  // Watches nothing when the manifest has no "achievements". `stored` is the player's file.
  Achievements(Emulator &emulator, const DebugTools &debug, const std::filesystem::path &manifest,
               std::filesystem::path stored);

private:
  struct Entry {
    std::string id;
    std::string title;
    std::vector<GuestCondition> when;
    bool held = false;
  };
  struct Earned {
    // Seconds since 1970; 0 for one a loaded file already had.
    int64_t at = 0;
    // The Debug menu had been used since the game was started.
    bool casual = false;
  };

  void update();
  void keep(const Entry &entry, Earned earned);
  void load();
  void save() const;

  Emulator &emulator_;
  const DebugTools &debug_;
  std::filesystem::path stored_;
  // A file is loaded and the game in play while these hold.
  std::vector<GuestCondition> playing_;
  std::vector<Entry> entries_;
  // By id; one no longer in the list stays.
  std::map<std::string, Earned> earned_;
  bool inPlay_ = false;
  uint32_t debugUses_ = 0;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
