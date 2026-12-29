// Start in a fixed scene the game holds the player in (docs/plans/scene-skip.md): the game's own
// ticks run inside the frame until the player is free again. Pressed with no text up, it stops at
// the first one, which says what the scene gave; pressed at a text, it reads on through every one.
// A scene may go from its actors' texts to a script and back: the press goes on with it, through
// the cutscene skip.
#pragma once

#include <stdint.h>

namespace z3dmods {

// Message_GetState()'s numbers, the same in both games. The rest wait for more than A: a choice's
// answer (4), the ocarina (7 to 9), and MM3D's prompts past 10.
inline constexpr int32_t kTextNone = 0;
constexpr bool textReadsOn(int32_t state) {
  return state == 1 || state == 2 || state == 3 || state == 5 || state == 6 || state == 10;
}

// Game is the title's layout: enabled, startDown, held, scripted, leaving, textState and
// pressAdvance, all static.
// startDown: Start in the pad's held word. Its press is found here: the game leaves it out of its
// pressed word while a camera look holds the player (Dodongo's Cavern's switch, OoT3D).
// held: the player is in one of the game's fixed scenes, where the game ignores Start.
// scripted: a scripted cutscene (the cutscene skip's) is up.
// leaving: a scene change is asked.
// pressAdvance: A in the next tick's pressed word, which the text box and its actor take.
template <typename Game> class SceneSkip {
public:
  // After a tick of the game's update: whether to run another in this frame. `scriptSkipped`: the
  // cutscene skip ran it.
  bool tick(void *play, bool scriptSkipped) {
    reachedScript_ = false;
    const bool held = Game::held(play);
    // Held when the frame's first tick began, so the game ignored its Start.
    const bool heldBefore = held_;
    held_ = held;
    const bool down = Game::startDown(play);
    const bool pressed = down && !startDown_;
    startDown_ = down;
    const int32_t text = Game::textState(play);
    // An actor starts its script by asking for it, and may let the player go meanwhile.
    readTicks_ = reads_ ? kFollowTicks : readTicks_ - (readTicks_ != 0 ? 1 : 0);
    if (readTicks_ != 0 && Game::scripted(play) && !Game::leaving(play)) {
      ticks_ = 0;
      reads_ = false;
      readTicks_ = 0;
      reachedScript_ = true;
      return false;
    }
    const bool follows = followsScript(play, scriptSkipped, held, text);
    if (ticks_ == 0 && !follows && !(heldBefore && pressed && Game::enabled())) {
      reads_ = false;
      return false;
    }
    if (ticks_ == 0) {
      reads_ = text != kTextNone;
    }
    const bool waits = text != kTextNone && !(reads_ && textReadsOn(text));
    if (ticks_ == (reads_ ? kMaxReadTicks : kMaxTicks) || !held || waits || Game::scripted(play) ||
        Game::leaving(play)) {
      ticks_ = 0;
      reads_ = false;
      return false;
    }
    ticks_++;
    return true;
  }

  // Whether Start skips what is on now, the cutscene skip's scripts with it: the app's Skip button.
  static bool skippable(void *play) {
    return Game::enabled() && !Game::leaving(play) && (Game::scripted(play) || Game::held(play));
  }

  // The last tick stopped reading at a script, which is the cutscene skip's to end.
  bool reachedScript() const {
    return reachedScript_;
  }

  // Before that tick, once the frame's own presses are dropped.
  void beforeTick(void *play) const {
    if (reads_ && Game::textState(play) != kTextNone) {
      Game::pressAdvance(play);
    }
  }

private:
  // Ticks between an actor's text and its script, either way round, that are one scene's.
  static constexpr uint32_t kFollowTicks = 8;
  // Well past the longest scene's length, without and with its texts.
  static constexpr uint32_t kMaxTicks = 600;
  static constexpr uint32_t kMaxReadTicks = 3600;

  // A script skipped while a text was up has ended, and that text, its actor's, is still to be
  // read. One that opens later says what the scene gave, and is left up.
  bool followsScript(const void *play, bool scriptSkipped, bool held, int32_t text) {
    if (text == kTextNone || Game::leaving(play)) {
      followTicks_ = 0;
      return false;
    }
    if (scriptSkipped) {
      followTicks_ = kFollowTicks;
      return false;
    }
    if (followTicks_ == 0 || Game::scripted(play)) {
      return false;
    }
    followTicks_--;
    if (!held) {
      return false;
    }
    followTicks_ = 0;
    return textReadsOn(text);
  }

  bool held_ = false;
  bool startDown_ = false;
  bool reads_ = false;
  bool reachedScript_ = false;
  uint32_t readTicks_ = 0;
  uint32_t followTicks_ = 0;
  uint32_t ticks_ = 0;
};

} // namespace z3dmods
