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
constexpr size_t kFewPitches = 5;
// In frames: a song begins after a rest, or a tune's middle would do; it ends with a pause, or its
// last note held; notes further apart than kApart are not one song.
constexpr int kRest = 40;
constexpr int kPause = 45;
constexpr int kHeld = 90;
constexpr int kApart = 150;

// A note whose pitch goes this fast one way, in semitones a frame, may be a slide between two; how
// many of these are left out by turns, among so many of the last notes.
constexpr float kSlide = 0.05F;
constexpr size_t kSlidesTried = 6;
constexpr size_t kLookBack = 14;

// A note this short, in frames, on the way from one pitch to another beyond it is hurried past:
// where between the two it lies says little. It counts as this far off, if it is at least so far
// from both.
constexpr int kHurried = 15;
constexpr float kHurriedOff = 0.5F;
constexpr float kBetween = 1.5F;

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

// The notes as heard, and as they are with each of the last few slides between them left out: a
// slow slide holds near enough to a pitch to pass for a quick note, and a quick note slides.
std::vector<std::vector<SongEar::Run>> SongEar::heardRuns(bool withSounding) const {
  std::vector<HeardNote> notes = finder_.notes();
  if (const HeardNote *note = finder_.sounding(); withSounding && note != nullptr) {
    notes.push_back(*note);
  }
  std::vector<size_t> slides;
  for (size_t back = 1; back <= std::min(notes.size(), kLookBack); ++back) {
    const size_t at = notes.size() - back;
    if (notes[at].slide > kSlide && slides.size() < kSlidesTried) {
      slides.push_back(at);
    }
  }
  std::vector<std::vector<Run>> ways;
  for (uint32_t without = 0; without < 1U << slides.size(); ++without) {
    std::vector<Run> &runs = ways.emplace_back();
    int end = 0;
    for (size_t at = 0; at < notes.size(); ++at) {
      const auto slide = std::ranges::find(slides, at);
      const auto bit = static_cast<uint32_t>(slide - slides.begin());
      if (slide != slides.end() && ((without >> bit) & 1U) != 0) {
        continue;
      }
      const HeardNote &note = notes[at];
      const int rest = note.start - end;
      if (rest > kApart) {
        runs.clear();
      }
      end = note.end;
      join(runs, {note.pitch, 1, note.end - note.start + 1, runs.empty() || rest >= kRest});
    }
  }
  return ways;
}

// Whether the note at `at` was hurried past, where the melody too goes one way through it.
bool SongEar::hurried(std::span<const Run> heard, const Melody &melody, size_t at) {
  if (at == 0 || at + 1 == heard.size() || heard[at].frames > kHurried) {
    return false;
  }
  const float way = melody.runs[at + 1].pitch > melody.runs[at - 1].pitch ? 1.0F : -1.0F;
  const auto through = [&](std::span<const Run> runs, float least) {
    return (runs[at].pitch - runs[at - 1].pitch) * way > least &&
           (runs[at + 1].pitch - runs[at].pitch) * way > least;
  };
  return through(melody.runs, 0.0F) && through(heard, kBetween);
}

// The notes' root mean square distance from the melody's in the key and width of steps that fit
// best, by the notes that were not hurried past; kFar when any one is too far.
float SongEar::distance(std::span<const Run> heard, const Melody &melody) {
  if (heard.size() < kFewPitches && !std::equal(heard.begin(), heard.end(), melody.runs.begin(),
                                                [](const Run &one, const Run &two) {
                                                  return one.strikes == two.strikes;
                                                })) {
    return kFar;
  }
  std::vector<bool> loose(heard.size());
  float count = 0;
  float heardMean = 0;
  float songMean = 0;
  for (size_t at = 0; at < heard.size(); ++at) {
    loose[at] = hurried(heard, melody, at);
    if (!loose[at]) {
      count += 1;
      heardMean += heard[at].pitch;
      songMean += melody.runs[at].pitch;
    }
  }
  heardMean /= count;
  songMean /= count;
  float both = 0;
  float own = 0;
  for (size_t at = 0; at < heard.size(); ++at) {
    if (!loose[at]) {
      const float step = melody.runs[at].pitch - songMean;
      both += step * (heard[at].pitch - heardMean);
      own += step * step;
    }
  }
  const float width = std::clamp(both / own, kNarrower, kWider);
  float sum = 0;
  for (size_t at = 0; at < heard.size(); ++at) {
    float off = std::abs(heard[at].pitch - heardMean - width * (melody.runs[at].pitch - songMean));
    if (loose[at]) {
      off = std::min(off, kHurriedOff);
    }
    if (off > kNearEach) {
      return kFar;
    }
    sum += off * off;
  }
  return std::sqrt(sum / static_cast<float>(heard.size()));
}

// The melody the last of the runs heard are, if one is clearly the nearest.
const SongEar::Melody *SongEar::match(const std::vector<std::vector<Run>> &ways) const {
  const Melody *nearest = nullptr;
  float least = kFar;
  float next = kFar;
  for (const Melody &melody : melodies_) {
    float away = kFar;
    for (const std::vector<Run> &heard : ways) {
      if (melody.runs.size() < 2 || melody.runs.size() > heard.size()) {
        continue;
      }
      const auto part = std::span(heard).last(melody.runs.size());
      if (part.front().rested) {
        away = std::min(away, distance(part, melody));
      }
    }
    if (away == kFar) {
      continue;
    }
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
    std::vector<std::vector<Run>> ways = heardRuns(false);
    std::erase_if(ways, [&](const std::vector<Run> &runs) {
      return runs.empty() || std::abs(runs.back().pitch - sounding->pitch) < kOnePitch;
    });
    if (!ways.empty()) {
      found = match(ways);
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
