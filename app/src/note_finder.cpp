#include "note_finder.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace z3d::app {
namespace {

// A pitch this near a note's, in semitones, is the note's: a voice wavers by up to half of one.
constexpr float kSameNote = 0.9F;
// This many frames within kSteady of each other begin a note; a glide's are not.
constexpr size_t kSteadyFrames = 5;
constexpr float kSteady = 0.7F;
// Silence this long ends a note; less is a flaw in the sound.
constexpr int kSilentFrames = 5;
// A note that falls below this share of its loudest, then rises by as much, is struck again.
constexpr float kStruckAgain = 0.45F;

float median(std::vector<float> values) {
  const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
  std::nth_element(values.begin(), middle, values.end());
  return *middle;
}

} // namespace

void NoteFinder::clear() {
  notes_.clear();
  sounding_ = false;
  strays_.clear();
}

float NoteFinder::slide() const {
  const auto ends = static_cast<std::ptrdiff_t>(std::max<size_t>(2, pitches_.size() / 4));
  const float went = median({pitches_.end() - ends, pitches_.end()}) -
                     median({pitches_.begin(), pitches_.begin() + ends});
  return std::abs(went) / static_cast<float>(pitches_.size());
}

void NoteFinder::end() {
  if (sounding_) {
    note_.slide = slide();
    notes_.push_back(note_);
  }
  sounding_ = false;
}

// The strays, once the last of them agree, as the note that sounds now.
void NoteFinder::begin() {
  if (strays_.size() < kSteadyFrames) {
    return;
  }
  const auto from = strays_.end() - static_cast<std::ptrdiff_t>(kSteadyFrames);
  const auto [low, high] = std::minmax_element(from, strays_.end());
  if (*high - *low > kSteady) {
    return;
  }
  end();
  pitches_.assign(from, strays_.end());
  strays_.clear();
  note_ = {median(pitches_), now_ - static_cast<int>(kSteadyFrames) + 1, now_};
  sounding_ = true;
  loud_ = 0;
  quiet_ = 0;
}

void NoteFinder::take(const PitchFrame &frame) {
  strays_.clear();
  if (frame.level > loud_) {
    loud_ = frame.level;
    quiet_ = frame.level;
  }
  quiet_ = std::min(quiet_, frame.level);
  if (quiet_ < loud_ * kStruckAgain && frame.level * kStruckAgain > quiet_) {
    end();
    pitches_.clear();
    note_ = {frame.pitch, now_, now_};
    sounding_ = true;
    loud_ = frame.level;
    quiet_ = frame.level;
  }
  pitches_.push_back(frame.pitch);
  note_.pitch = median(pitches_);
  note_.end = now_;
}

void NoteFinder::add(const PitchFrame &frame) {
  ++now_;
  if (!frame.voiced) {
    if (++silent_ >= kSilentFrames) {
      end();
      strays_.clear();
    }
    return;
  }
  silent_ = 0;
  if (sounding_ && std::abs(frame.pitch - note_.pitch) <= kSameNote) {
    take(frame);
    return;
  }
  strays_.push_back(frame.pitch);
  begin();
}

} // namespace z3d::app
