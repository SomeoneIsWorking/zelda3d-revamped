// Hears one of the ocarina's songs in a player's humming, whistling or playing (docs/plans/0105):
// by the steps between its notes, so in any key.
#pragma once

#include "note_finder.hpp"
#include "pitch_tracker.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace z3d::app {

inline constexpr uint8_t kOcarinaNotes = 5;

struct OcarinaSong {
  // Whatever the caller knows the song by.
  int id = 0;
  // By the ocarina's five notes, low to high, 0 to 4.
  std::vector<uint8_t> notes;
  // Playing it by mistake would cost the player something: it has to fit better than others.
  bool grave = false;
};

class SongEar {
public:
  // Listens for these songs from now on.
  void listenFor(const std::vector<OcarinaSong> &songs);
  // Takes in mono sound at PitchTracker::kRate; the id of a song it completes.
  std::optional<int> hear(std::span<const float> samples);
  // Forgets what was heard so far.
  void forget();
  [[nodiscard]] const std::vector<HeardNote> &notes() const {
    return finder_.notes();
  }

private:
  // Notes at one pitch, one after another.
  struct Run {
    float pitch = 0;
    int strikes = 1;
    int frames = 0;
    // It began after a rest.
    bool rested = false;
  };
  struct Melody {
    int id = 0;
    std::vector<Run> runs;
    // Another song goes on from this one's end.
    bool continued = false;
    bool grave = false;
  };

  static void join(std::vector<Run> &runs, const Run &next);
  [[nodiscard]] std::vector<std::vector<Run>> heardRuns(bool withSounding) const;
  [[nodiscard]] static bool hurried(std::span<const Run> heard, const Melody &melody, size_t at);
  [[nodiscard]] static float distance(std::span<const Run> heard, const Melody &melody);
  [[nodiscard]] const Melody *match(const std::vector<std::vector<Run>> &ways) const;
  std::optional<int> judge();

  std::vector<Melody> melodies_;
  PitchTracker tracker_;
  NoteFinder finder_;
  std::vector<PitchFrame> frames_;
  // How many notes had ended when they were last judged.
  size_t judged_ = 0;
};

} // namespace z3d::app
