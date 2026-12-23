#include "pitch_tracker.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace z3d::app {
namespace {

constexpr size_t kHop = PitchTracker::kRate / PitchTracker::kFramesPerSecond;
// The samples compared with themselves later: two periods of a low voice.
constexpr size_t kWindow = 2048;
// The periods looked for: 4000 Hz, above a whistle, down to 70 Hz, a low hum.
constexpr size_t kShortest = PitchTracker::kRate / 4000;
constexpr size_t kLongest = PitchTracker::kRate / 70;
constexpr size_t kNeeded = kWindow + kLongest + 1;
// A period fits when what differs after it is less than this share of what differs on average.
constexpr float kFits = 0.15F;
// Quieter than this (-54 dB) is silence.
constexpr float kSilence = 0.002F;
constexpr float kConcertA = 440.0F;
constexpr float kConcertANumber = 69.0F;
constexpr float kOctave = 12.0F;

// The sum of the squared differences of the window and the sound `lag` later, in lanes the
// compiler can put in one register.
float differenceAt(const float *sound, size_t lag) {
  constexpr size_t kLanes = 8;
  std::array<float, kLanes> sums{};
  for (size_t at = 0; at < kWindow; at += kLanes) {
    for (size_t lane = 0; lane < kLanes; ++lane) {
      const float apart = sound[at + lane] - sound[at + lane + lag];
      sums[lane] += apart * apart;
    }
  }
  float sum = 0;
  for (const float each : sums) {
    sum += each;
  }
  return sum;
}

} // namespace

PitchFrame PitchTracker::frame(std::span<const float> sound) {
  PitchFrame result;
  float power = 0;
  for (const float sample : sound.first(kWindow)) {
    power += sample * sample;
  }
  result.level = std::sqrt(power / static_cast<float>(kWindow));
  if (result.level < kSilence) {
    return result;
  }
  // Each lag's difference over the mean of the shorter lags', which starts at 1.
  difference_.assign(kLongest + 1, 1.0F);
  float sum = 0;
  for (size_t lag = 1; lag <= kLongest; ++lag) {
    const float apart = differenceAt(sound.data(), lag);
    sum += apart;
    difference_[lag] = sum > 0 ? apart * static_cast<float>(lag) / sum : 1.0F;
  }
  // The first dip that fits, at its foot: later ones are the period's multiples.
  size_t lag = kShortest;
  while (lag < kLongest && difference_[lag] >= kFits) {
    ++lag;
  }
  while (lag < kLongest && difference_[lag + 1] < difference_[lag]) {
    ++lag;
  }
  if (lag >= kLongest) {
    return result;
  }
  // The foot between samples, on the parabola through the three about it.
  const float before = difference_[lag - 1];
  const float at = difference_[lag];
  const float after = difference_[lag + 1];
  const float bend = before - 2 * at + after;
  const float offset = bend > 0 ? std::clamp((before - after) / (2 * bend), -0.5F, 0.5F) : 0.0F;
  const float hertz = static_cast<float>(kRate) / (static_cast<float>(lag) + offset);
  result.pitch = kConcertANumber + kOctave * std::log2(hertz / kConcertA);
  result.voiced = true;
  return result;
}

void PitchTracker::add(std::span<const float> samples, std::vector<PitchFrame> &frames) {
  held_.insert(held_.end(), samples.begin(), samples.end());
  size_t from = 0;
  for (; from + kNeeded <= held_.size(); from += kHop) {
    frames.push_back(frame(std::span<const float>(held_).subspan(from, kNeeded)));
  }
  held_.erase(held_.begin(), held_.begin() + static_cast<std::ptrdiff_t>(from));
}

} // namespace z3d::app
