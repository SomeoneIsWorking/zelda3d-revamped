#include "ocarina_listener.hpp"

#include "app_config.hpp"
#include "game_options.hpp"
#include "pitch_tracker.hpp"
#include "slot_link.hpp"

#include <SDL3/SDL.h>
#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <system_error>

namespace z3d::app {
namespace {

// The sound taken at a time: 10 ms.
constexpr size_t kBlock = PitchTracker::kRate / PitchTracker::kFramesPerSecond;
constexpr std::chrono::milliseconds kBlockTime{10};
// How many of the last notes the log tells of when listening ends.
constexpr size_t kNotesTold = 40;
constexpr uint32_t kRows = 32;

using Block = std::array<float, kBlock>;
// Fills the block with what was heard since the last, and gives how much; it does not wait.
using Source = std::function<size_t(Block &)>;

// The system's own choice of microphone; nothing, with the reason logged, when it cannot be opened.
Source microphone() {
  const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, PitchTracker::kRate};
  const std::shared_ptr<SDL_AudioStream> stream(
      SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &spec, nullptr, nullptr),
      SDL_DestroyAudioStream);
  if (!stream || !SDL_ResumeAudioStreamDevice(stream.get())) {
    lucent::warn("ocarina", "no microphone: {}", SDL_GetError());
    return {};
  }
  return [stream](Block &block) {
    const int bytes = SDL_GetAudioStreamData(stream.get(), block.data(), sizeof(block));
    return bytes > 0 ? static_cast<size_t>(bytes) / sizeof(float) : size_t{0};
  };
}

// A test's sound, as fast as it would be heard, then silence.
Source recording(const std::filesystem::path &path) {
  const auto file = std::make_shared<std::ifstream>(path, std::ios::binary);
  if (!*file) {
    lucent::warn("ocarina", "cannot read {}", path.string());
    return {};
  }
  return [file, next = std::chrono::steady_clock::now()](Block &block) mutable -> size_t {
    if (std::chrono::steady_clock::now() < next) {
      return 0;
    }
    next += kBlockTime;
    block = {};
    file->read(reinterpret_cast<char *>(block.data()), sizeof(block));
    return block.size();
  };
}

} // namespace

OcarinaListener::OcarinaListener(Emulator &emulator, const SlotLink &link,
                                 const GameOptions &options, const AppConfig &config,
                                 const std::filesystem::path &manifest)
    : emulator_(emulator), link_(link), options_(options), file_(config.microphone),
      keep_(config.userDir / "keep-microphone"), deaf_(config.silent && config.microphone.empty()),
      fields_(LinkFields::read(manifest)) {
  if (!fields_ || !fields_->has("heard_song")) {
    return;
  }
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

OcarinaListener::~OcarinaListener() {
  if (thread_.joinable()) {
    {
      const std::scoped_lock lock(mutex_);
      leaving_ = true;
      ++request_;
    }
    changed_.notify_one();
    thread_.join();
  }
}

std::vector<OcarinaSong> OcarinaListener::songsOf(const LinkFields &fields, uint32_t rows) const {
  std::vector<OcarinaSong> songs;
  std::array<uint8_t, sizeof(uint32_t)> word{};
  const auto number = [&](std::string_view field) {
    return emulator_.read(fields.at(field), word) ? SDL_Swap32LE(std::bit_cast<uint32_t>(word))
                                                  : 0U;
  };
  const uint32_t table = number("song_table");
  const uint32_t grave = number("grave_songs");
  std::vector<uint8_t> row(fields.at("song_row"));
  for (uint32_t index = 0; index < kRows; ++index) {
    if (((rows >> index) & 1U) == 0 ||
        !emulator_.read(table + index * static_cast<uint32_t>(row.size()), row) ||
        row.front() >= row.size()) {
      continue;
    }
    OcarinaSong song{static_cast<int>(index),
                     {row.begin() + 1, row.begin() + 1 + row.front()},
                     ((grave >> index) & 1U) != 0};
    // Not a song of the ocarina's five notes: an empty row.
    if (!song.notes.empty() && std::ranges::all_of(song.notes, [](uint8_t note) {
          return note < kOcarinaNotes;
        })) {
      songs.push_back(std::move(song));
    }
  }
  return songs;
}

bool OcarinaListener::allowed(bool wanted) {
#ifdef SDL_PLATFORM_ANDROID
  if (!wanted) {
    if (*leave_ == Leave::Refused) {
      *leave_ = Leave::NotAsked;
    }
    return false;
  }
  if (*leave_ == Leave::NotAsked) {
    *leave_ = Leave::Asked;
    auto answer = std::make_unique<std::shared_ptr<std::atomic<Leave>>>(leave_);
    const auto answered = [](void *given, const char * /*permission*/, bool granted) {
      const std::unique_ptr<std::shared_ptr<std::atomic<Leave>>> state(
          static_cast<std::shared_ptr<std::atomic<Leave>> *>(given));
      lucent::info("ocarina", "the microphone is {}", granted ? "allowed" : "refused");
      **state = granted ? Leave::Given : Leave::Refused;
    };
    if (SDL_RequestAndroidPermission("android.permission.RECORD_AUDIO", answered, answer.get())) {
      (void)answer.release();
    } else {
      lucent::warn("ocarina", "the microphone cannot be asked for: {}", SDL_GetError());
      *leave_ = Leave::Refused;
    }
  }
  return *leave_ == Leave::Given;
#else
  return wanted;
#endif
}

void OcarinaListener::update() {
  if (!fields_) {
    return;
  }
  const LinkFields &fields = *fields_;
  std::array<uint8_t, sizeof(uint32_t)> learned{};
  const bool listens = allowed(options_.ocarinaMicrophone() && !deaf_) && link_.alive() &&
                       emulator_.read(fields.at("learned_songs"), learned);
  listenFor(fields, listens ? SDL_Swap32LE(std::bit_cast<uint32_t>(learned)) : 0);
  if (const int heard = heard_.exchange(0); heard != 0 && rows_ != 0) {
    const std::array<uint8_t, 1> row{static_cast<uint8_t>(heard)};
    (void)emulator_.write(fields.at("heard_song"), row);
  }
}

void OcarinaListener::listenFor(const LinkFields &fields, uint32_t rows) {
  if (rows == rows_) {
    return;
  }
  rows_ = rows;
  std::vector<OcarinaSong> songs = songsOf(fields, rows);
  if (!thread_.joinable()) {
    if (songs.empty()) {
      return;
    }
    // Here, on the window's thread, where SDL wants it.
    if (file_.empty() && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
      lucent::warn("ocarina", "no microphone: {}", SDL_GetError());
      deaf_ = true;
      return;
    }
    thread_ = std::thread([this] {
      work();
    });
  }
  {
    const std::scoped_lock lock(mutex_);
    songs_ = std::move(songs);
    ++request_;
    heard_ = 0;
  }
  changed_.notify_one();
}

void OcarinaListener::work() {
  uint32_t done = 0;
  while (true) {
    std::vector<OcarinaSong> songs;
    {
      std::unique_lock lock(mutex_);
      changed_.wait(lock, [&] {
        return leaving_ || request_ != done;
      });
      if (leaving_) {
        return;
      }
      done = request_;
      songs = songs_;
    }
    if (!songs.empty()) {
      listen(songs, done);
    }
  }
}

void OcarinaListener::listen(const std::vector<OcarinaSong> &songs, uint32_t request) {
  const Source source = file_.empty() ? microphone() : recording(file_);
  if (!source) {
    return;
  }
  lucent::info("ocarina", "listening for {} songs", songs.size());
  SongEar ear;
  ear.listenFor(songs);
  std::ofstream kept;
  if (std::error_code none; std::filesystem::exists(keep_, none)) {
    kept.open(keep_.string() + "-" + std::to_string(std::time(nullptr)) + ".f32", std::ios::binary);
    lucent::info("ocarina", "keeping what is heard");
  }
  Block block{};
  while (request_ == request) {
    const size_t count = source(block);
    if (count == 0) {
      std::this_thread::sleep_for(kBlockTime / 2);
      continue;
    }
    if (kept.is_open()) {
      kept.write(reinterpret_cast<const char *>(block.data()),
                 static_cast<std::streamsize>(count * sizeof(float)));
    }
    if (const auto song = ear.hear(std::span<const float>(block).first(count))) {
      lucent::info("ocarina", "heard song {}", *song);
      const std::scoped_lock lock(mutex_);
      if (request_ == request) {
        heard_ = *song + 1;
      }
    }
  }
  std::string notes;
  const std::span<const HeardNote> all(ear.notes());
  for (const HeardNote &note : all.last(std::min(all.size(), kNotesTold))) {
    notes += std::format(" {:.1f}/{}", note.pitch, note.end - note.start + 1);
  }
  lucent::info("ocarina", "not listening; notes since the last song (pitch/hundredths):{}",
               notes.empty() ? " none" : notes);
}

} // namespace z3d::app
