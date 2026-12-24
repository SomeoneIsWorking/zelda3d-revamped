// The notes in a run of pitch frames: stretches where the pitch holds, whatever glides, wavers or
// breaths lie between and in them.
#pragma once

#include "pitch_tracker.hpp"

#include <vector>

namespace z3d::app {

struct HeardNote {
  float pitch = 0;
  // In frames, from the first frame ever added.
  int start = 0;
  int end = 0;
  // How fast its pitch went one way, in semitones a frame: a slow slide between notes does, a note
  // does not.
  float slide = 0;
};

class NoteFinder {
public:
  void add(const PitchFrame &frame);
  // The notes that have ended.
  [[nodiscard]] const std::vector<HeardNote> &notes() const {
    return notes_;
  }
  // The note sounding now, its end the last frame it was heard in; null in silence.
  [[nodiscard]] const HeardNote *sounding() const {
    return sounding_ ? &note_ : nullptr;
  }
  // Frames added so far.
  [[nodiscard]] int now() const {
    return now_;
  }
  // Forgets the notes; the one sounding stays out too.
  void clear();

private:
  void end();
  void begin();
  void take(const PitchFrame &frame);
  [[nodiscard]] float slide() const;

  std::vector<HeardNote> notes_;
  HeardNote note_;
  bool sounding_ = false;
  // The sounding note's pitches so far.
  std::vector<float> pitches_;
  // Frames away from the note's pitch, which start the next one once they agree.
  std::vector<float> strays_;
  // The note's loudest since it began or last grew quiet, and its quietest since then.
  float loud_ = 0;
  float quiet_ = 0;
  int silent_ = 0;
  int now_ = 0;
};

} // namespace z3d::app
