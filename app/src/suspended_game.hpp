// The game goes on at the moment it was left after Android has ended the app in the background
// (docs/plans/0169-android-a-killed-game-resumes.md), on shared/game-suspend: as the app is left
// the running game's whole state goes to a file of its own under <user>/suspended/, never among
// the saves, and the next start loads it, once. Coming back to an app that still runs, quitting it
// and going to the title picker remove the file.
#pragma once

#include "app_config.hpp"
#include "emulator.hpp"
#include "window_presence.hpp"

#include <game_suspend/keeper.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace z3d::app {

class GameWindow;

class SuspendedGame {
public:
  // What a game reads as it boots, beside its files: it is booted with the same to load the state.
  struct Boot {
    uint8_t language = 0;
    std::vector<std::string> layers;
    bool operator==(const Boot &) const = default;
  };
  // A game to go on with.
  struct Left {
    std::string game;
    Boot boot;
    // A menu of the app's held it.
    bool held = false;
    // The Debug menu was used: its achievements count as casual (achievements.hpp).
    bool debugged = false;
  };

  SuspendedGame(GameWindow &window, const std::filesystem::path &userDir);

  // As the app starts: the game to go on with, among `ready`, those whose set is there. Every
  // state that is not to be gone on with is removed, with why in the log: another version's or
  // set's, a damaged one, one that ended a start before, one from before the game's last save.
  [[nodiscard]] std::optional<Left> next(const std::vector<GameSetup> &ready);
  // Loads it into its game, just booted. False when it did not load: the state is gone and
  // `emulator` is not to be run.
  [[nodiscard]] bool load(Emulator &emulator, const Left &left);

  // A game in play, whose state is written as the app is left, while this lives. One at a time.
  class Playing {
  public:
    struct Asked {
      // Whether the Debug menu was used.
      std::function<bool()> debugged;
      // Why there can be no state at this moment; empty when there can.
      std::function<std::string()> refusal;
    };
    Playing(SuspendedGame &owner, Emulator &emulator, const GameSetup &game, Boot boot,
            Asked asked);
    ~Playing();
    Playing(const Playing &) = delete;
    Playing &operator=(const Playing &) = delete;
    Playing(Playing &&) = delete;
    Playing &operator=(Playing &&) = delete;

    // A menu of the app's is over it, or no longer.
    void hold(bool held) {
      held_ = held;
    }
    // Before the game boots again to be played on (kept_play.hpp): the state now stands in for the
    // one a leave cannot have until the next Playing.
    void keepOverBoot();

  private:
    friend class SuspendedGame;
    [[nodiscard]] game_suspend::Taken take(std::chrono::steady_clock::time_point deadline) const;

    SuspendedGame &owner_;
    Emulator &emulator_;
    const GameSetup &game_;
    Boot boot_;
    Asked asked_;
    bool held_ = false;
    uint32_t frames_ = 0;
    Emulator::Observation frameObservation_;
  };

  // The player quit the game, or left it for the title picker. An app that is away is ended by the
  // system, not by the player: its state stays.
  void quit(const std::string &game);

  // From any thread: returns once the state of a game that is being left is on the disk, or there
  // is none to write, or after `limit`.
  static void awaitLeave(std::chrono::milliseconds limit);

private:
  void changed(SurfaceChange change);
  void leave();
  // The loaded state worked, or the player leaves again: its file goes.
  void loadedWell();
  void drop(const std::string &game, const std::string &why);
  [[nodiscard]] std::string refusal(const game_suspend::Header &header,
                                    const std::vector<GameSetup> &ready) const;
  [[nodiscard]] game_suspend::Facts factsOf(const GameSetup &game) const;

  GameWindow &window_;
  std::filesystem::path userDir_;
  std::filesystem::path folder_;
  game_suspend::Store store_;
  const Playing *playing_ = nullptr;
  // A state stands in while the game boots again.
  bool standsIn_ = false;
  std::optional<game_suspend::Resume> loaded_;
  game_suspend::Keeper keeper_;
  WindowPresence::Watch presence_;
};

} // namespace z3d::app
