#include "song_ear.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace z3d::app {
namespace {

// The ocarina's notes D4, F4, A4, B4 and D5, in semitones from the first.
constexpr std::array<float, kOcarinaNotes> kNotePitch{0, 3, 7, 9, 12};
// Notes nearer than this are one pitch: the songs' smallest step is two semitones.
constexpr float kOnePitch = 1.0F;
// How far a song may be from the notes heard, once both are in one key: on average (the root mean
// square) and at any one note.
constexpr float kNearOverall = 0.7F;
constexpr float kNearEach = 1.5F;
// The next nearest song has to be this much farther.
constexpr float kClearlyNearer = 0.2F;
// Both, of a grave song.
constexpr float kGraveNear = 0.45F;
constexpr float kGraveNearer = 0.5F;
// People make wide steps narrower or wider; the whole song's steps are scaled by up to this.
constexpr float kNarrower = 0.93F;
constexpr float kWider = 1.07F;
// A song with fewer pitches than this in a row needs its repeated notes struck as often too.
constexpr size_t kFewPitches = 4;
// In frames: a song begins after a rest, or a tune's middle would do; it ends with a pause, or its
// last note held; notes further apart than kApart are not one song.
constexpr int kRest = 40;
constexpr int kPause = 45;
constexpr int kHeld = 90;
constexpr int kApart = 150;

constexpr float kFar = std::numeric_limits<float>::infinity();

} // namespace

void SongEar::join(std::vector<Run> &runs, const Run &next) {
  if (runs.empty() || next.rested || std::abs(runs.back().pitch - next.pitch) >= kOnePitch) {
    runs.push_back(next);
    return;
  }
  Run &last = runs.back();
  const auto had = static_cast<float>(last.frames);
  const auto more = static_cast<float>(next.frames);
  last.pitch = (last.pitch * had + next.pitch * more) / (had + more);
  last.strikes += next.strikes;
  last.frames += next.frames;
}

void SongEar::listenFor(const std::vector<OcarinaSong> &songs) {
  melodies_.clear();
  for (const OcarinaSong &song : songs) {
    Melody melody{song.id, {}, false, song.grave};
    for (const uint8_t note : song.notes) {
      join(melody.runs, {kNotePitch.at(note), 1, 1, melody.runs.empty()});
    }
    melodies_.push_back(std::move(melody));
  }
  for (Melody &melody : melodies_) {
    melody.continued = std::ranges::any_of(melodies_, [&](const Melody &other) {
      return other.runs.size() > melody.runs.size() &&
             std::equal(melody.runs.begin(), melody.runs.end(), other.runs.begin(),
                        [](const Run &one, const Run &two) {
                          return one.pitch == two.pitch;
                        });
    });
  }
}

void SongEar::forget() {
  finder_.clear();
  judged_ = 0;
}

std::vector<SongEar::Run> SongEar::heardRuns(bool withSounding) const {
  std::vector<Run> runs;
  int end = 0;
  const auto add = [&](const HeardNote &note) {
    const int rest = note.start - end;
    if (rest > kApart) {
      runs.clear();
    }
    end = note.end;
    join(runs, {note.pitch, 1, note.end - note.start + 1, runs.empty() || rest >= kRest});
  };
  std::ranges::for_each(finder_.notes(), add);
  if (withSounding) {
    if (const HeardNote *note = finder_.sounding()) {
      add(*note);
    }
  }
  return runs;
}

// The notes' root mean square distance from the melody's in the key and width of steps that fit
// best; kFar when any one is too far.
float SongEar::distance(std::span<const Run> heard, const Melody &melody) {
  const auto count = static_cast<float>(heard.size());
  if (heard.size() < kFewPitches && !std::equal(heard.begin(), heard.end(), melody.runs.begin(),
                                                [](const Run &one, const Run &two) {
                                                  return one.strikes == two.strikes;
                                                })) {
    return kFar;
  }
  float heardMean = 0;
  float songMean = 0;
  for (size_t at = 0; at < heard.size(); ++at) {
    heardMean += heard[at].pitch / count;
    songMean += melody.runs[at].pitch / count;
  }
  float both = 0;
  float own = 0;
  for (size_t at = 0; at < heard.size(); ++at) {
    const float step = melody.runs[at].pitch - songMean;
    both += step * (heard[at].pitch - heardMean);
    own += step * step;
  }
  const float width = std::clamp(both / own, kNarrower, kWider);
  float sum = 0;
  for (size_t at = 0; at < heard.size(); ++at) {
    const float off = heard[at].pitch - heardMean - width * (melody.runs[at].pitch - songMean);
    if (std::abs(off) > kNearEach) {
      return kFar;
    }
    sum += off * off;
  }
  return std::sqrt(sum / count);
}

// The melody the last of the runs heard are, if one is clearly the nearest.
const SongEar::Melody *SongEar::match(const std::vector<Run> &heard) const {
  const Melody *nearest = nullptr;
  float least = kFar;
  float next = kFar;
  for (const Melody &melody : melodies_) {
    if (melody.runs.size() < 2 || melody.runs.size() > heard.size()) {
      continue;
    }
    const auto part = std::span(heard).last(melody.runs.size());
    const float away = part.front().rested ? distance(part, melody) : kFar;
    // Of two that fit, the longer explains more of what was heard.
    const bool longer =
        nearest != nullptr && away < kNearOverall && melody.runs.size() > nearest->runs.size();
    if (away < least || longer) {
      next = longer ? kFar : least;
      least = away;
      nearest = &melody;
    } else if (nearest == nullptr || melody.runs.size() >= nearest->runs.size()) {
      next = std::min(next, away);
    }
  }
  if (nearest == nullptr) {
    return nullptr;
  }
  const float near = nearest->grave ? kGraveNear : kNearOverall;
  const float nearer = nearest->grave ? kGraveNearer : kClearlyNearer;
  return least < near && next - least > nearer ? nearest : nullptr;
}

std::optional<int> SongEar::judge() {
  const HeardNote *sounding = finder_.sounding();
  const std::vector<HeardNote> &notes = finder_.notes();
  const bool held = sounding != nullptr && sounding->end - sounding->start >= kHeld;
  const bool paused =
      sounding == nullptr && !notes.empty() && finder_.now() - notes.back().end >= kPause;
  const Melody *found = nullptr;
  if (held || paused) {
    found = match(heardRuns(held));
  } else if (sounding != nullptr && notes.size() != judged_) {
    // The melody went on: what came before the new pitch may be a whole song.
    judged_ = notes.size();
    const std::vector<Run> runs = heardRuns(false);
    if (!runs.empty() && std::abs(runs.back().pitch - sounding->pitch) >= kOnePitch) {
      found = match(runs);
      if (found != nullptr && found->continued) {
        found = nullptr;
      }
    }
  }
  if (found == nullptr) {
    return std::nullopt;
  }
  forget();
  return found->id;
}

std::optional<int> SongEar::hear(std::span<const float> samples) {
  frames_.clear();
  tracker_.add(samples, frames_);
  std::optional<int> song;
  for (const PitchFrame &frame : frames_) {
    finder_.add(frame);
    if (const auto found = judge()) {
      song = found;
    }
  }
  return song;
}

} // namespace z3d::app
