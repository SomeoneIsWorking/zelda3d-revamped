#include "suspended_game.hpp"

#include "app_update.hpp"
#include "game_window.hpp"

#include "common/file_util.h"
#include "common/scm_rev.h"
#include "common/settings.h"
#include "core/file_sys/archive_source_sd_savedata.h"

#include <lucent/log.h>
#include <lucent/text.h>

#include <algorithm>
#include <charconv>
#include <condition_variable>
#include <cstdio>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

namespace z3d::app {
namespace {

using Clock = std::chrono::steady_clock;

constexpr const char *kCorePart = "core";
constexpr std::chrono::milliseconds kLongestLeave{4000};
// The game ran on this many frames after its state was loaded: the state works.
constexpr uint32_t kWorkingFrames = 30;

// The facts beside a state.
constexpr const char *kSet = "set";
constexpr const char *kDump = "dump";
constexpr const char *kSaves = "saves";
constexpr const char *kLanguage = "language";
constexpr const char *kLayers = "layers";
constexpr const char *kHeld = "held";
constexpr const char *kDebugged = "debugged";

// Whoever waits for a leave (awaitLeave).
struct Leaving {
  std::mutex mutex;
  std::condition_variable over;
  bool playing = false;
  bool written = false;
};
Leaving &leaving() {
  static Leaving one;
  return one;
}
void tellLeaving(bool Leaving::*what, bool now) {
  {
    const std::lock_guard lock(leaving().mutex);
    leaving().*what = now;
  }
  leaving().over.notify_all();
}

int64_t msSince(Clock::time_point begun) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begun).count();
}

// This build of the app, on this core: the core refuses another revision's states itself.
std::string writer() {
  return std::format("z3d {}, core {}", AppUpdate::version(), std::string(Common::g_scm_rev));
}

std::string stampOf(const std::filesystem::path &file) {
  std::error_code error;
  const auto written = std::filesystem::last_write_time(file, error);
  return error ? std::string() : std::format("{}", written.time_since_epoch().count());
}

// What lies on the card for the game, by name and content.
std::string savesOf(const GameSetup &game) {
  const uint64_t title =
      std::stoull(lucent::text::utf8(game.options.parent_path().filename()), nullptr, 16);
  const std::filesystem::path folder =
      std::filesystem::path(FileSys::ArchiveSource_SDSaveData::GetSaveDataPathFor(
          FileUtil::GetUserPath(FileUtil::UserPath::SDMCDir), title));
  // The core writes through the C library, which may hold a save's last bytes back.
  std::fflush(nullptr);
  std::map<std::string, size_t> files;
  std::error_code none;
  for (const auto &entry : std::filesystem::recursive_directory_iterator(folder, none)) {
    if (entry.is_regular_file(none)) {
      std::ifstream file(entry.path(), std::ios::binary);
      const std::string bytes((std::istreambuf_iterator<char>(file)),
                              std::istreambuf_iterator<char>());
      files[lucent::text::utf8(entry.path().lexically_relative(folder))] =
          std::hash<std::string>{}(bytes);
    }
  }
  std::string all;
  for (const auto &[name, hash] : files) {
    all += std::format("{} {:x}\n", name, hash);
  }
  return all;
}

std::string joined(const std::vector<std::string> &names) {
  std::string all;
  for (const std::string &name : names) {
    all += name + '\n';
  }
  return all;
}

std::vector<std::string> split(std::string_view all) {
  std::vector<std::string> names;
  for (size_t end = all.find('\n'); end != std::string_view::npos; end = all.find('\n')) {
    names.emplace_back(all.substr(0, end));
    all.remove_prefix(end + 1);
  }
  return names;
}

std::string factOf(const game_suspend::Facts &facts, const char *name) {
  const auto found = facts.find(name);
  return found == facts.end() ? std::string() : found->second;
}

uintmax_t bytesIn(const std::filesystem::path &folder) {
  uintmax_t bytes = 0;
  std::error_code none;
  for (const auto &entry : std::filesystem::directory_iterator(folder, none)) {
    bytes += entry.file_size(none);
  }
  return bytes;
}

// Frames that run while the app is away are for nobody, and the window has no surface for them.
class Unshown {
public:
  Unshown() : shown_(Settings::values.present_to_window) {
    Settings::values.present_to_window = false;
  }
  ~Unshown() {
    Settings::values.present_to_window = shown_;
  }
  Unshown(const Unshown &) = delete;
  Unshown &operator=(const Unshown &) = delete;
  Unshown(Unshown &&) = delete;
  Unshown &operator=(Unshown &&) = delete;

private:
  bool shown_;
};

} // namespace

SuspendedGame::SuspendedGame(GameWindow &window, const std::filesystem::path &userDir)
    : window_(window), userDir_(userDir), folder_(userDir / "suspended"),
      store_(folder_, game_suspend::sameWriter(writer())),
      keeper_(store_,
              [this](Clock::time_point deadline) -> game_suspend::Taken {
                if (playing_ == nullptr) {
                  return game_suspend::NotNow{"The game is starting."};
                }
                return playing_->take(deadline);
              }),
      presence_(window.presence().watch([this](SurfaceChange change) {
        changed(change);
      })) {
}

game_suspend::Facts SuspendedGame::factsOf(const GameSetup &game) const {
  return {{kSet, game.inputs + " " + stampOf(userDir_ / game.options)},
          {kDump, lucent::text::utf8(game.rom)},
          {kSaves, savesOf(game)}};
}

std::string SuspendedGame::refusal(const game_suspend::Header &header,
                                   const std::vector<GameSetup> &ready) const {
  if (!header.unusable.empty()) {
    return header.unusable;
  }
  if (header.tried) {
    return "An earlier start ended while it was loading it.";
  }
  const auto game = std::ranges::find(ready, header.game, &GameSetup::name);
  if (game == ready.end()) {
    return "Its game is not set up.";
  }
  const game_suspend::Facts now = factsOf(*game);
  if (factOf(header.facts, kSet) != now.at(kSet) || factOf(header.facts, kDump) != now.at(kDump)) {
    return "The game's files have changed since.";
  }
  if (factOf(header.facts, kSaves) != now.at(kSaves)) {
    return "The game's save has changed since.";
  }
  return {};
}

void SuspendedGame::drop(const std::string &game, const std::string &why) {
  lucent::warn("suspend", "{}: not gone on with, and removed: {}", game, why);
  keeper_.clear(game);
}

std::optional<SuspendedGame::Left> SuspendedGame::next(const std::vector<GameSetup> &ready) {
  std::optional<Left> found;
  for (const game_suspend::Header &header : store_.states()) {
    if (const std::string why = refusal(header, ready); !why.empty()) {
      drop(header.game, why);
    } else if (found) {
      drop(header.game, "Another game was left later.");
    } else {
      // Checked as a whole only once it is loaded.
      const std::string language = factOf(header.facts, kLanguage);
      uint8_t number = 0;
      std::from_chars(language.data(), language.data() + language.size(), number);
      found = {.game = header.game,
               .boot = {.language = number, .layers = split(factOf(header.facts, kLayers))},
               .held = factOf(header.facts, kHeld) == "1",
               .debugged = factOf(header.facts, kDebugged) == "1"};
    }
  }
  return found;
}

bool SuspendedGame::load(Emulator &emulator, const Left &left) {
  const auto begun = Clock::now();
  auto read = keeper_.resume(left.game);
  if (const auto *refused = std::get_if<game_suspend::Refusal>(&read)) {
    drop(left.game, refused->reason);
    return false;
  }
  loaded_.emplace(std::move(std::get<game_suspend::Resume>(read)));
  game_suspend::Reading &reading = loaded_->reading();
  const int64_t checked = msSince(begun);
  if (!reading.open(kCorePart) || !emulator.readState([&reading](std::span<std::byte> into) {
        return reading.get(into);
      })) {
    loaded_->failed();
    loaded_.reset();
    drop(left.game, "It did not load.");
    return false;
  }
  lucent::info("suspend", "{}: on again after {} ms, {} of them the check of the file", left.game,
               msSince(begun), checked);
  return true;
}

void SuspendedGame::loadedWell() {
  if (loaded_) {
    loaded_->done();
    loaded_.reset();
  }
}

void SuspendedGame::quit(const std::string &game) {
  if (window_.away()) {
    return;
  }
  loadedWell();
  keeper_.clear(game);
}

void SuspendedGame::changed(SurfaceChange change) {
  if (change == SurfaceChange::Left) {
    leave();
    tellLeaving(&Leaving::written, true);
  } else if (change == SurfaceChange::Back) {
    tellLeaving(&Leaving::written, false);
    keeper_.returned();
  }
}

void SuspendedGame::leave() {
  if (playing_ == nullptr && !standsIn_) {
    return;
  }
  loadedWell();
  const auto begun = Clock::now();
  const game_suspend::Left left = keeper_.leave(kLongestLeave);
  switch (left.kept) {
  case game_suspend::Left::Kept::Now:
    lucent::info("suspend", "written in {} ms, {} bytes", msSince(begun), bytesIn(folder_));
    break;
  case game_suspend::Left::Kept::Earlier:
    standsIn_ = false;
    lucent::info("suspend", "the state from before the game's boot stands in: {}", left.reason);
    break;
  case game_suspend::Left::Kept::Nothing:
    lucent::warn("suspend", "not written: {}", left.reason);
    break;
  }
}

bool SuspendedGame::awaitLeave(std::chrono::milliseconds limit) {
  std::unique_lock lock(leaving().mutex);
  return leaving().over.wait_for(lock, limit, [] {
    return leaving().written || !leaving().playing;
  });
}

SuspendedGame::Playing::Playing(SuspendedGame &owner, Emulator &emulator, const GameSetup &game,
                                Boot boot, Asked asked)
    : owner_(owner), emulator_(emulator), game_(game), boot_(std::move(boot)),
      asked_(std::move(asked)), frameObservation_(emulator.onFrame([this] {
        owner_.keeper_.service();
        if (frames_ < kWorkingFrames) {
          ++frames_;
          if (frames_ == kWorkingFrames) {
            owner_.loadedWell();
          }
        }
      })) {
  owner_.keeper_.service();
  owner_.playing_ = this;
  if (std::exchange(owner_.standsIn_, false)) {
    owner_.keeper_.forget();
  }
  tellLeaving(&Leaving::playing, true);
}

SuspendedGame::Playing::~Playing() {
  tellLeaving(&Leaving::playing, false);
  owner_.playing_ = nullptr;
}

void SuspendedGame::Playing::keepOverBoot() {
  const game_suspend::Taken taken = take(Clock::now() + kLongestLeave);
  const auto *state = std::get_if<game_suspend::State>(&taken);
  owner_.standsIn_ = state != nullptr && !owner_.keeper_.keep(*state);
}

game_suspend::Taken SuspendedGame::Playing::take(Clock::time_point deadline) const {
  if (std::string why = asked_.refusal(); !why.empty()) {
    return game_suspend::NotNow{std::move(why)};
  }
  const Unshown unshown;
  const auto begun = Clock::now();
  if (!emulator_.settle(deadline)) {
    return game_suspend::NotNow{"The game was busy with a file."};
  }
  const int64_t settled = msSince(begun);
  game_suspend::Facts facts = owner_.factsOf(game_);
  facts[kLanguage] = std::to_string(boot_.language);
  facts[kLayers] = joined(boot_.layers);
  facts[kHeld] = held_ ? "1" : "0";
  facts[kDebugged] = asked_.debugged() ? "1" : "0";
  const auto write = [this, settled](game_suspend::Output &out) {
    const auto from = Clock::now();
    Clock::duration packing{};
    uint64_t bytes = 0;
    emulator_.writeState([&](std::span<const std::byte> piece) {
      const auto put = Clock::now();
      out.put(piece);
      packing += Clock::now() - put;
      bytes += piece.size();
    });
    const int64_t packed = std::chrono::duration_cast<std::chrono::milliseconds>(packing).count();
    lucent::info("suspend",
                 "{} ms until it could stop, {} ms for {} bytes of state, {} ms to pack "
                 "and write them",
                 settled, msSince(from) - packed, bytes, packed);
  };
  return game_suspend::State{.game = game_.name,
                             .writer = writer(),
                             .facts = std::move(facts),
                             .parts = {{.name = kCorePart, .version = 1, .write = write}}};
}

} // namespace z3d::app
