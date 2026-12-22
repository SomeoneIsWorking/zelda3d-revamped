// Start in a fixed scene the game holds the player in (docs/plans/scene-skip.md): the game's own
// ticks run inside the frame until the player is free again. Pressed with no text up, it stops at
// the first one, which says what the scene gave; pressed at a text, it reads on through every one.
#pragma once

#include <stdint.h>

namespace z3dmods {

// Message_GetState()'s numbers, the same in both games. The rest wait for more than A: a choice's
// answer (4), the ocarina (7 to 9), and MM3D's prompts past 10.
inline constexpr int32_t kTextNone = 0;
constexpr bool textReadsOn(int32_t state) {
  return state == 1 || state == 2 || state == 3 || state == 5 || state == 6 || state == 10;
}

// Game is the title's layout: enabled, startDown, held, stopped, textState and pressAdvance, all
// static.
// startDown: Start in the pad's held word. Its press is found here: the game leaves it out of its
// pressed word while a camera look holds the player (Dodongo's Cavern's switch, OoT3D).
// held: the player is in one of the game's fixed scenes, where the game ignores Start.
// stopped: a scripted cutscene (the cutscene skip's) or a scene change is up.
// pressAdvance: A in the next tick's pressed word, which the text box and its actor take.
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
      reads_ = false;
      return false;
    }
    const int32_t text = Game::textState(play);
    if (ticks_ == 0) {
      reads_ = text != kTextNone;
    }
    const bool waits = text != kTextNone && !(reads_ && textReadsOn(text));
    if (ticks_ == (reads_ ? kMaxReadTicks : kMaxTicks) || !held || waits || Game::stopped(play)) {
      ticks_ = 0;
      reads_ = false;
      return false;
    }
    ticks_++;
    return true;
  }

  // Before that tick, once the frame's own presses are dropped.
  void beforeTick(void *play) const {
    if (reads_ && Game::textState(play) != kTextNone) {
      Game::pressAdvance(play);
    }
  }

private:
  // Well past the longest scene's length, without and with its texts.
  static constexpr uint32_t kMaxTicks = 600;
  static constexpr uint32_t kMaxReadTicks = 3600;

  bool held_ = false;
  bool startDown_ = false;
  bool reads_ = false;
  uint32_t ticks_ = 0;
};

} // namespace z3dmods
