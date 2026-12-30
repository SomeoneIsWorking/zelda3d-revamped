#include "kept_play.hpp"

#include "emulator.hpp"
#include "game_window.hpp"

#include "audio_core/sink_details.h"
#include "common/settings.h"

#include <lucent/log.h>

#include <array>
#include <span>

namespace z3d::app {
namespace {

// Frames between two asks, and those an ask has to be answered in.
constexpr uint32_t kAskAgain = 20;
constexpr uint32_t kAnswerFrames = 4;
// Of the game's time: a boot to the title, and a scene's load.
constexpr uint32_t kReturnFrames = 60 * 60;

uint32_t wordAt(const Emulator &emulator, uint32_t address) {
  std::array<uint8_t, 4> bytes{};
  if (!emulator.read(address, bytes)) {
    return 0;
  }
  uint32_t word = 0;
  for (size_t i = bytes.size(); i-- > 0;) {
    word = word << 8U | bytes.at(i);
  }
  return word;
}

} // namespace

PlayKeeper::PlayKeeper(Emulator &emulator, const DebugTools &debug,
                       const std::filesystem::path &manifest)
    : emulator_(emulator), debug_(debug), link_(LinkFields::read(manifest)) {
  if (link_ && !link_->has("kept_file")) {
    link_.reset();
  }
}

bool PlayKeeper::request(const LinkFields &link, DebugAsk what) {
  const std::array<uint8_t, 1> kind{static_cast<uint8_t>(what)};
  return emulator_.write(link.at("debug_ask"), kind);
}

PlayKeeper::Answer PlayKeeper::ask() {
  const DebugState state = debug_.state();
  if (!link_ || state == DebugState::NotInPlay) {
    return Answer::Nowhere;
  }
  if (state != DebugState::Ready || ++sinceAsked_ < kAskAgain) {
    return Answer::Later;
  }
  sinceAsked_ = 0;
  const LinkFields &link = *link_;
  constexpr std::array<uint8_t, 4> kNone{};
  if (!emulator_.write(link.at("kept_size"), kNone) || !request(link, DebugAsk::Keep)) {
    return Answer::Later;
  }
  for (uint32_t frame = 0; frame < kAnswerFrames; ++frame) {
    emulator_.runFrames(1, Emulator::Capture::None);
    const uint32_t size = wordAt(emulator_, link.at("kept_size"));
    if (size == 0) {
      continue;
    }
    kept_.file.resize(size);
    kept_.place.resize(size_t{link.at("kept_words")} * 4);
    return emulator_.read(wordAt(emulator_, link.at("kept_file")), kept_.file) &&
                   emulator_.read(link.at("kept_place"), kept_.place)
               ? Answer::Kept
               : Answer::Later;
  }
  return Answer::Later;
}

PlayKeeper::Kept PlayKeeper::take() {
  return std::move(kept_);
}

bool PlayKeeper::goBack(const Kept &kept, const GameWindow &window) {
  if (!link_) {
    lucent::warn("z3d", "kept play: not gone back to");
    return false;
  }
  const LinkFields &link = *link_;
  bool asked = false;
  for (uint32_t frame = 0; frame < kReturnFrames && !window.closeRequested(); ++frame) {
    emulator_.runFrames(1, Emulator::Capture::None);
    if (asked) {
      if (debug_.state() != DebugState::NotInPlay) {
        lucent::info("z3d", "kept play: back after {} frames", frame);
        return true;
      }
      continue;
    }
    const uint32_t file = wordAt(emulator_, link.at("kept_file"));
    if (file != 0) {
      asked = emulator_.write(file, kept.file) &&
              emulator_.write(link.at("kept_place"), kept.place) && request(link, DebugAsk::Return);
    }
  }
  lucent::warn("z3d", "kept play: not gone back to");
  return false;
}

UnseenBoot::UnseenBoot()
    : frameLimit_(Settings::values.frame_limit.GetValue()),
      vsync_(Settings::values.use_vsync.GetValue()),
      sink_(static_cast<int>(Settings::values.output_type.GetValue())) {
  Settings::values.present_to_window = false;
  Settings::values.frame_limit = 0.0;
  Settings::values.use_vsync = false;
  Settings::values.output_type = AudioCore::SinkType::Null;
}

UnseenBoot::~UnseenBoot() {
  restore();
}

void UnseenBoot::restore() {
  if (!unseen_) {
    return;
  }
  unseen_ = false;
  Settings::values.present_to_window = true;
  Settings::values.frame_limit = frameLimit_;
  Settings::values.use_vsync = vsync_;
  Settings::values.output_type = static_cast<AudioCore::SinkType>(sink_);
}

void UnseenBoot::shown(Emulator &emulator) {
  if (unseen_) {
    restore();
    emulator.setSound();
  }
}

} // namespace z3d::app
