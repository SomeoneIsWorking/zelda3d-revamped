// The actor track of frame interpolation (docs/plans/replay-interpolation.md): each live actor's
// world position, shape rotation and height over it, which Actor_Draw builds its model matrix from,
// and its focus, which the draw's camera update reads in first person, blended between two ticks, and the player's
// limb turns, which his draw adds to the skeleton's joints. An actor pairs by its address and id
// while it is in an actor list in both.
#pragma once

#include "core/section_replay.h"
#include "emulator.hpp"
#include "motion_blend.hpp"

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace z3d::app {

// Guest offsets from the manifest's "interpolation" table.
struct ActorAddresses {
  uint32_t play;  // the global holding the play state's pointer
  uint32_t lists; // the actor lists in the play state
  uint32_t listCount;
  uint32_t listSize; // one list's entry
  uint32_t listHead; // in an entry
  uint32_t next;     // in an actor
  uint32_t id;
  uint32_t position;
  uint32_t shapeRotation;
  uint32_t shapeHeight;
  uint32_t focusPosition;
  uint32_t focusRotation;
  // An 8-bit turn the draw of actors with this id steps itself (OoT3D's Player_Draw, its damage
  // flash): blended, then stepped once by the replay's draw.
  struct DrawPhase {
    int16_t id;
    uint32_t offset;
  };
  std::optional<DrawPhase> drawPhase;
  // The turns the draw of the actor with this id puts on its skeleton's head and upper body: the
  // player's, whose upper body carries an aimed item's pitch.
  struct Limbs {
    int16_t id;
    uint32_t head;
    uint32_t upper;
  };
  std::optional<Limbs> limbs;
};

class ActorTrack {
public:
  explicit ActorTrack(const ActorAddresses &addresses) : addresses_(addresses) {
  }

  // Takes the tick's live actors from the section's start; another play state pairs none. Where the
  // draw ran the camera again (`cameraDrawn`) the player's focus is the one the draw left: his draw
  // moves it to his head, that camera starts from it, and the view the replay blends is the one it
  // made. His draw shows his whole body unless his focus is close before that view's eye.
  void sample(Core::SectionReplay &replay, const Emulator &emulator, bool cameraDrawn);
  struct Counts {
    uint64_t paired = 0;
    uint64_t unpaired = 0;
  };
  // The paired actors' positions, rotations and focus a fraction `t` of the way from the previous
  // tick.
  Counts inputs(float t, std::vector<Core::SectionReplay::Input> &out) const;
  // Where the player stood at the previous tick and at this one; nothing where he is not in both.
  [[nodiscard]] std::optional<Moved> player() const;
  // The live actors of this tick with that id, paired with the previous tick's.
  [[nodiscard]] std::vector<uint32_t> pairedWithId(int16_t id) const;

private:
  struct Sample {
    int16_t id = 0;
    Vec3 position{};
    Vec3s shapeRotation{};
    float shapeHeight = 0.0F;
    Vec3 focusPosition{};
    Vec3s focusRotation{};
    uint8_t drawPhase = 0;
    Vec3s headRotation{};
    Vec3s upperRotation{};
  };

  ActorAddresses addresses_;
  uint32_t play_ = 0;
  std::unordered_map<uint32_t, Sample> previous_;
  std::unordered_map<uint32_t, Sample> current_;
};

} // namespace z3d::app
