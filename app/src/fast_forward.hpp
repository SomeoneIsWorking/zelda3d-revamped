// Fast-forward (docs/plans/0192-fast-forward.md): the running game at the speed its option names,
// switched on and off by the player. It holds only while the game itself runs (player.hpp): the
// app's screens over it stand still, and it goes on behind them as it was. Faster, the sound is
// pressed together at its own pitch.
#pragma once

namespace z3d::app {

class Emulator;
class GameOptions;

class FastForward {
public:
  FastForward(Emulator &emulator, const GameOptions &options)
      : emulator_(emulator), options_(options) {
  }
  ~FastForward();
  FastForward(const FastForward &) = delete;
  FastForward &operator=(const FastForward &) = delete;
  FastForward(FastForward &&) = delete;
  FastForward &operator=(FastForward &&) = delete;

  // Switched by the player; nothing with the option off.
  void toggle();
  // The game runs, or the app holds it.
  void setRunning(bool running);
  // The option's speed, times the console's; 1 with it off.
  [[nodiscard]] double speed() const;
  // The game runs faster, or will once it goes on.
  [[nodiscard]] bool on() const {
    return wanted_ && speed() > 1.0;
  }

private:
  void apply();

  Emulator &emulator_;
  const GameOptions &options_;
  bool wanted_ = false;
  bool running_ = false;
  double applied_ = 1.0;
};

} // namespace z3d::app
