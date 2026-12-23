// The pitch of a voice, a whistle or an instrument in a run of sound: the YIN method (de Cheveigné
// and Kawahara, 2002), a frame every 10 ms.
#pragma once

#include <span>
#include <vector>

namespace z3d::app {

struct PitchFrame {
  // In semitones as MIDI numbers them (69 is 440 Hz); meaningless unless `voiced`.
  float pitch = 0;
  // The frame's loudness, the root mean square of samples from -1 to 1.
  float level = 0;
  bool voiced = false;
};

class PitchTracker {
public:
  static constexpr int kRate = 48000;
  static constexpr int kFramesPerSecond = 100;

  // Takes in mono samples at kRate and adds each frame they complete to `frames`.
  void add(std::span<const float> samples, std::vector<PitchFrame> &frames);

private:
  [[nodiscard]] PitchFrame frame(std::span<const float> sound);

  std::vector<float> held_;
  std::vector<float> difference_;
};

} // namespace z3d::app
