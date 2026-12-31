// The way from one area to the next (docs/plans/0176-area-changes.md), shared by both games: the
// fade or wipe run several times a tick, and the app told while the next area loads, which it then
// does as fast as the machine can.
#pragma once

#include "guest.hpp"
#include "slot_link.hpp"

#include <stdint.h>

namespace z3dmods {

// PlayState.transitionMode while the transition's instance runs.
inline constexpr uint8_t kTransitionRunning = 3;
// The link block's loading.
enum AreaLoading : uint8_t { kNotLoading, kLoading, kLoadingHeld };
// How many times as fast as the game's an area change's fade or wipe runs.
inline constexpr int32_t kAreaChangeSpeed = 3;

// Game has the layout, kTransition, kTransitionMode, kUpdate, kIsDone and kRunning, and the rate
// the game passes its instance's update, rate().
template <typename Game> class AreaChange {
public:
  // In front of a play update. A script's own transitions keep their time with its music.
  static void before(void *play, bool faster) {
    if (!faster || Game::inScript(play) ||
        guest::read<uint8_t>(play, Game::kTransitionMode) != kTransitionRunning) {
      return;
    }
    uint8_t *const instance = static_cast<uint8_t *>(play) + Game::kTransition;
    const auto update = guest::read<void (*)(void *, int32_t)>(instance, Game::kUpdate);
    const auto isDone = guest::read<int32_t (*)(void *)>(instance, Game::kIsDone);
    for (int32_t step = 1; step < kAreaChangeSpeed && isDone(instance) == 0; ++step) {
      update(instance, Game::rate());
    }
  }

  // After it: the play state that has ended goes on to a load.
  static void after(const void *play, bool faster) {
    slotLink().loading =
        faster && guest::read<uint8_t>(play, Game::kRunning) == 0 ? kLoading : kNotLoading;
  }
};

} // namespace z3dmods
