// Watches a running game for its achievements (docs/plans/0109-achievements.md): each has
// conditions on the game's own memory, and is earned when they turn true in play. What a loaded
// file already has is kept as had earlier, with no time.
#pragma once

#include "achievement_book.hpp"
#include "emulator.hpp"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <vector>

namespace z3d::app {

class DebugTools;

class Achievements {
public:
  // `manifest` is the running set's z3d-options.json. Watches nothing when the book has no
  // achievements of its game.
  Achievements(Emulator &emulator, const DebugTools &debug, AchievementBook &book,
               const std::filesystem::path &manifest);

  // One just earned, for the player to be told of, and how long they have been: 0 to 1.
  struct Notice {
    const Achievement *achievement = nullptr;
    float through = 0.0F;
  };
  // Without an achievement when there is none to tell of.
  [[nodiscard]] Notice notice() const;

private:
  void update();

  Emulator &emulator_;
  const DebugTools &debug_;
  AchievementBook &book_;
  const AchievementBook::Game *game_ = nullptr;
  // Whether each of the list's conditions held at the last frame.
  std::vector<bool> held_;
  bool inPlay_ = false;
  uint32_t debugUses_ = 0;
  // Earned and not told to the end yet; the first since that frame.
  std::deque<const Achievement *> untold_;
  uint64_t toldSince_ = 0;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
