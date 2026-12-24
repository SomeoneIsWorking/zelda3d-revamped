#include "achievements.hpp"

#include "debug_tools.hpp"

#include <chrono>

namespace z3d::app {
namespace {

// How long a notice is up, in the game's frames: five seconds.
constexpr uint64_t kNoticeFrames = 300;

} // namespace

Achievements::Achievements(Emulator &emulator, const DebugTools &debug, AchievementBook &book,
                           const std::filesystem::path &manifest)
    : emulator_(emulator), debug_(debug), book_(book), game_(book.game(manifest.parent_path())) {
  if (game_ == nullptr) {
    return;
  }
  held_.resize(game_->list.size());
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

void Achievements::update() {
  const uint64_t frame = emulator_.framesRun();
  if (!untold_.empty() && frame - toldSince_ >= kNoticeFrames) {
    untold_.pop_front();
    toldSince_ = frame;
  }
  if (!allHold(game_->playing, emulator_)) {
    inPlay_ = false;
    return;
  }
  // A file just loaded, or the Debug menu's doing (a loaded state too): what holds now was not
  // earned.
  const bool given = !inPlay_ || debug_.uses() != debugUses_;
  inPlay_ = true;
  debugUses_ = debug_.uses();
  for (size_t i = 0; i < held_.size(); ++i) {
    const Achievement &one = game_->list[i];
    const bool holds = allHold(one.when, emulator_);
    if (holds && !held_[i]) {
      Earned earned;
      if (!given) {
        const auto now = std::chrono::system_clock::now().time_since_epoch();
        earned = {.at = std::chrono::duration_cast<std::chrono::seconds>(now).count(),
                  .casual = debugUses_ != 0};
      }
      if (book_.keep(*game_, one, earned) && !book_.toldElsewhere()) {
        if (untold_.empty()) {
          toldSince_ = frame;
        }
        untold_.push_back(&one);
      }
    }
    held_[i] = holds;
  }
}

Achievements::Notice Achievements::notice() const {
  if (untold_.empty()) {
    return {};
  }
  return {untold_.front(), static_cast<float>(emulator_.framesRun() - toldSince_) /
                               static_cast<float>(kNoticeFrames)};
}

} // namespace z3d::app
