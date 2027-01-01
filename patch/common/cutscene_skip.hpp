// Start ends a cutscene inside the frame it is pressed: the game's own ticks run, undrawn, until
// its script ends. Every tick is a whole one, because the actors live through the script's cues: a
// walk is a speed over the frames left, and a cue passed over leaves its actor standing where it
// was (docs/plans/cutscene-skip.md).
#pragma once

#include <stdint.h>

namespace z3dmods {

// Game is the title's layout: enabled, interpret, running, settingUp, frame, startPressed,
// transitionStarted, textIsChoice, messageIsChoice, closeMessage and learnSong, all static.
template <typename Game> class CutsceneSkip {
public:
  // The interpreter's call in a tick.
  void step(void *play, void *cutscene, const void *script) {
    idleTicks_ = 0;
    stepped_ = false;
    const uint16_t frame = Game::frame(cutscene);
    const bool began = Game::running(cutscene);
    Game::interpret(play, cutscene, script);
    if (!Game::running(cutscene)) {
      // A joined press waits, the frames drawn, while its script is set up. One the game marks
      // unskippable plays.
      if (began || !Game::settingUp(cutscene)) {
        release();
      }
      return;
    }
    joined_ = false;
    if (!latched_ && Game::enabled() && Game::startPressed(play, cutscene)) {
      latched_ = true;
    }
    if (!latched_) {
      return;
    }
    if (Game::transitionStarted(play)) {
      // The next scene's cutscene is another one, even in its first tick.
      release();
      return;
    }
    // The game gives a song when the player has played it after its teacher.
    Game::learnSong(script, frame);
    // A text command holds its end frame until the message has closed, stepping the frame back.
    stepped_ = Game::frame(cutscene) == frame || closeText(play, script, frame);
  }

  // After a tick of the game's update: whether to run another in this frame.
  bool tick() {
    const bool more = latched_ && stepped_ && ticks_ < kMaxTicks;
    stepped_ = false;
    ticks_ = more ? ticks_ + 1 : 0;
    if (!more) {
      heldTicks_ = 0;
    }
    return more;
  }

  // The scene skip read its way to a script: its press is this skip's too.
  void join() {
    latched_ = true;
    idleTicks_ = 0;
    joined_ = true;
  }

  // Once a frame of play, before its update. The game calls the interpreter only while a script
  // runs, so a script that ended leaves the press held for a while; it still ends a script that
  // follows at once (the Deku Tree's speech, then its mouth), never a later one.
  void beginFrame() {
    if (idleTicks_ == (joined_ ? kSetupTicks : kChainTicks)) {
      release();
    } else {
      idleTicks_++;
    }
  }

private:
  // Frames without a script within which the next one is the same scene's.
  static constexpr uint32_t kChainTicks = 8;
  // Frames a script may take from being asked for to running: Zelda's in the courtyard takes 12.
  static constexpr uint32_t kSetupTicks = 60;
  // Past the longest script's end frame, with its texts' closing.
  static constexpr uint32_t kMaxTicks = 0x2000;
  // The ticks a closing text may take in one frame; the frame is drawn then, and the next goes on.
  static constexpr uint32_t kMaxHeldTicks = 60;

  void release() {
    latched_ = false;
    joined_ = false;
    closedFrame_ = 0;
    choiceFrame_ = 0;
  }

  // The text holding the script at `frame` is closed once, and the ticks go on until the game's
  // message update has finished closing it. A choice is left open, and the frames are drawn, until
  // the player has answered it; the answer's own text is then closed like any other. False: draw.
  bool closeText(void *play, const void *script, uint16_t frame) {
    if (Game::textIsChoice(script, frame) && !choiceAnswered(play, frame)) {
      return false;
    }
    if (closedFrame_ != frame) {
      Game::closeMessage(play);
      closedFrame_ = frame;
      heldTicks_ = 0;
    }
    return ++heldTicks_ < kMaxHeldTicks;
  }

  // A choice box prints before it asks, so its question is answered once it has asked and stopped.
  bool choiceAnswered(void *play, uint16_t frame) {
    if (choiceFrame_ != frame) {
      choiceFrame_ = frame;
      choiceAsked_ = false;
    }
    if (Game::messageIsChoice(play)) {
      choiceAsked_ = true;
      // An answer may ask again; its text is closed each time.
      closedFrame_ = 0;
      return false;
    }
    return choiceAsked_;
  }

  bool latched_ = false;
  // The press came through join(), and its script has not run yet.
  bool joined_ = false;
  bool choiceAsked_ = false;
  // The tick's script ran under the skip and waits for nothing the player does.
  bool stepped_ = false;
  uint16_t choiceFrame_ = 0;
  uint16_t closedFrame_ = 0;
  // Frames since the interpreter last ran.
  uint32_t idleTicks_ = 0;
  // Ticks run in this frame, and those a closing text has held.
  uint32_t ticks_ = 0;
  uint32_t heldTicks_ = 0;
};

} // namespace z3dmods
