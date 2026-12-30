// A game's mod set made from the player's own files: whether it is in the user folder, and the
// setup (app/setup/) run on the player's dump when it is not (docs/plans/setup-in-app.md).
#pragma once

#include "app_config.hpp"

#include "install/player_files.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace z3d::app {

class SetInstall {
public:
  // `player` may be told other folders between two setups.
  SetInstall(const setup::Kit &kit, const setup::PlayerFiles &player,
             std::filesystem::path userDir);
  // The app is leaving: a setup under way ends where it is, the last set as it was.
  ~SetInstall();
  SetInstall(const SetInstall &) = delete;
  SetInstall &operator=(const SetInstall &) = delete;
  SetInstall(SetInstall &&) = delete;
  SetInstall &operator=(SetInstall &&) = delete;

  // Whether the game's set in the user folder is the one the setup makes now.
  enum class State : uint8_t {
    Ready,
    Missing,
    // A set made from other inputs than the setup makes it from now (GameSetup::inputs), or with a
    // texture pack copied beside it since.
    Outdated,
  };
  [[nodiscard]] State state(const GameSetup &game) const;
  // Whether its set was made without a texture pack.
  [[nodiscard]] bool plain(const GameSetup &game) const;
  [[nodiscard]] bool wanted(const GameSetup &game) const {
    return state(game) != State::Ready;
  }
  // Begins the setup on a thread of its own.
  void start(const GameSetup &game);
  // False once the setup has ended.
  [[nodiscard]] bool running();
  // The stage the setup is at.
  [[nodiscard]] std::string lastLine() const;
  // Why the ended setup made no set, in the player's words when it is theirs to put right.
  [[nodiscard]] const std::string &failure() const {
    return failure_;
  }
  // Whether that is about the dump or the folder, and not something of the app's.
  [[nodiscard]] bool refused() const {
    return refused_;
  }
  // The ended setup left the set in place.
  [[nodiscard]] bool succeeded() const {
    return succeeded_;
  }
  // Whether a set has been made since this was last asked.
  [[nodiscard]] bool takeFresh() {
    return std::exchange(fresh_, false);
  }

private:
  // The textures folder of the game.
  [[nodiscard]] std::filesystem::path textures(const GameSetup &game) const;
  void work(const std::string &name);
  void say(const std::string &line);

  const setup::Kit &kit_;
  const setup::PlayerFiles &player_;
  std::filesystem::path userDir_;
  GameSetup game_;
  std::thread worker_;
  std::atomic<bool> ended_ = false;
  mutable std::mutex lineLock_;
  std::string line_;
  // The worker's until it has ended.
  std::string failure_;
  bool refused_ = false;
  bool succeeded_ = false;
  bool fresh_ = false;
};

// Makes the set of the game `config` names, a line a stage on standard output (--set-up); the
// process's exit status.
[[nodiscard]] int setUpAlone(const AppConfig &config);
// The same for every dump `config` was handed (--prepare), as a launcher's setup step: its lines
// are "progress <0..1> <text>", and "wrong-input <game> <why>" for a dump that is another. A set
// that is there and made from the same is left alone.
[[nodiscard]] int prepareAlone(const AppConfig &config);
// The player's folders as they are kept, with those `config` was given.
void takeFolders(setup::PlayerFiles &player, const AppConfig &config);
// The sets are missing until each is made again from what the player's folders hold then.
void forgetSets(const setup::Kit &kit, const std::filesystem::path &userDir);
// The dumps and mods folder `config` was handed for --play. A dump that is not its game's is
// Refused; with another mods folder than the last, the sets are missing until made again from it.
void takeHanded(const setup::Kit &kit, setup::PlayerFiles &player, const AppConfig &config);

} // namespace z3d::app
