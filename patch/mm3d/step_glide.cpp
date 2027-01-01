// Link glides over the steps of stairs (decomp docs/actors.md "The player's drawn height"). The
// game draws him, and has the camera follow him, a step's height behind where he stands, and lets
// that go by his speed: over half a step in the tick after it and the rest in the next, so that he
// bobs on every tread. Here it goes evenly until the next step.
#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

float magnitude(float value) {
  return value < 0.0F ? -value : value;
}

class StepGlide {
public:
  // What is left of `height`, the model's units he is drawn above where he stands, in a tick in
  // which the game would take `speed` from it.
  float fade(float height, float speed) {
    ticks_ = ticks_ < kNoStep ? ticks_ + 1 : kNoStep;
    if (magnitude(height - left_) >= kLowestStep) {
      // The next step comes as long after this one as this one came after the last. A rise in every
      // tick is a slope's.
      const int32_t ahead = ticks_ == kNoStep ? kFirstTicks : ticks_;
      speed_ = ahead > 1 ? magnitude(height) / static_cast<float>(ahead) : speed;
      ticks_ = 0;
    } else if (ticks_ == kNoStep) {
      speed_ = speed;
    }
    if (magnitude(height) <= speed_) {
      left_ = 0.0F;
    } else {
      left_ = height > 0.0F ? height - speed_ : height + speed_;
    }
    return left_;
  }

private:
  // Lower than the smallest stairs' steps, higher than all but a steep slope takes him in a tick.
  static constexpr float kLowestStep = 400.0F;
  static constexpr int32_t kFirstTicks = 3; // a run over the medium stairs
  static constexpr int32_t kNoStep = 13;    // ticks after which a step is the first of its stairs

  float left_ = 0.0F; // after the last tick
  float speed_ = 0.0F;
  int32_t ticks_ = kNoStep; // since the last step
};

constinit StepGlide stepGlide;

} // namespace

// In place of Player_UpdateCommon's Math_StepToF of PLAYER_STEP_HEIGHT to 0 (hooks.s).
void fadeStepHeight(float *height, float speed) {
  *height = stepGlide.fade(*height, speed);
}

} // namespace z3dmods::mm3d
