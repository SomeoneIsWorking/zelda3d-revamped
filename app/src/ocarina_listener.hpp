// Lets the player hum, whistle or play the ocarina's songs (docs/plans/0105): while the option is
// on and the game's ocarina is out, the microphone is listened to on a thread of its own, and a
// learned song heard in it (song_ear.hpp) goes to the patch, which plays it. The microphone is
// closed at all other times, and the sound is dropped as soon as it has been heard (but for keep_).
#pragma once

#include "emulator.hpp"
#include "link_fields.hpp"
#include "song_ear.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace z3d::app {

struct AppConfig;
class GameOptions;
class SlotLink;

class OcarinaListener {
public:
  OcarinaListener(Emulator &emulator, const SlotLink &link, const GameOptions &options,
                  const AppConfig &config, const std::filesystem::path &manifest);
  ~OcarinaListener();
  OcarinaListener(const OcarinaListener &) = delete;
  OcarinaListener &operator=(const OcarinaListener &) = delete;
  OcarinaListener(OcarinaListener &&) = delete;
  OcarinaListener &operator=(OcarinaListener &&) = delete;

private:
  enum class Leave : uint8_t { NotAsked, Asked, Given, Refused };

  // Whether the player lets the app hear: Android's are asked as soon as the option is on, and
  // again each time it is turned on after a refusal.
  [[nodiscard]] bool allowed(bool wanted);
  // After each frame: what to listen for now, and what was heard.
  void update();
  // The songs of the table's `rows`, by their row.
  [[nodiscard]] std::vector<OcarinaSong> songsOf(const LinkFields &fields, uint32_t rows) const;
  void listenFor(const LinkFields &fields, uint32_t rows);
  void work();
  // Until `request` is no longer the last.
  void listen(const std::vector<OcarinaSong> &songs, uint32_t request);

  Emulator &emulator_;
  const SlotLink &link_;
  const GameOptions &options_;
  std::filesystem::path file_;
  // Beside this file, where one was put by hand, each listening's sound is kept, to try the
  // recogniser on (app/tests/hear_song.cpp); nothing the app does makes it.
  std::filesystem::path keep_;
  // No microphone is opened: a silent run's.
  bool deaf_ = false;
  // The system answers on a thread of its own, maybe after this is gone.
  std::shared_ptr<std::atomic<Leave>> leave_ =
      std::make_shared<std::atomic<Leave>>(Leave::NotAsked);
  std::optional<LinkFields> fields_;
  // The rows listened for, as update() last asked.
  uint32_t rows_ = 0;

  std::mutex mutex_;
  std::condition_variable changed_;
  // Under the mutex: what to listen for, none for nothing, and whether to stop for good.
  std::vector<OcarinaSong> songs_;
  bool leaving_ = false;
  // Changes with each request, so the thread leaves the one it is on.
  std::atomic<uint32_t> request_ = 0;
  // A row heard, plus one, not yet handed to the patch; 0 for none.
  std::atomic<int> heard_ = 0;
  std::thread thread_;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
