// Start in a fixed scene the game holds the player in (docs/plans/scene-skip.md): the game's own
// ticks run inside the frame until the player is free again or a text is up.
#pragma once

#include <stdint.h>

namespace z3dmods {

// Game is the title's layout: enabled, startDown, held, stopped and dropPresses, all static.
// startDown: Start in the pad's held word. Its press is found here: the game leaves it out of its
// pressed word while a camera look holds the player (Dodongo's Cavern's switch, OoT3D).
// held: the player is in one of the game's fixed scenes, where the game ignores Start.
// stopped: a text box, a scripted cutscene (the cutscene skip's) or a scene change is up.
template <typename Game> class SceneSkip {
public:
  // After a tick of the game's update: whether to run another in this frame.
  bool tick(void *play) {
    const bool held = Game::held(play);
    // Held when the frame's first tick began, so the game ignored its Start.
    const bool heldBefore = held_;
    held_ = held;
    const bool down = Game::startDown(play);
    const bool pressed = down && !startDown_;
    startDown_ = down;
    if (ticks_ == 0 && !(heldBefore && pressed && Game::enabled())) {
      return false;
    }
    if (ticks_ == kMaxTicks || !held || Game::stopped(play)) {
      ticks_ = 0;
      return false;
    }
    ticks_++;
    // The frame's presses were the first tick's; the extra ticks see none.
    Game::dropPresses(play);
    return true;
  }

private:
  // Well past the longest scene's length.
  static constexpr uint32_t kMaxTicks = 600;

  bool held_ = false;
  bool startDown_ = false;
  uint32_t ticks_ = 0;
};

} // namespace z3dmods
