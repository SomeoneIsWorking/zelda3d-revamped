// The soft sprite track of frame interpolation (docs/plans/replay-interpolation.md): the game's
// soft sprite effects (EffectSs: dust, bubbles, ripples ...), each one's position blended between
// two ticks, and the regs its type's update works out for its draw (a ripple's radius and alpha)
// where the table names them. Liveness is the game's own list of effects in use; an effect pairs
// by its record while its type, update and spawn vector are unchanged and its life has not grown
// (a record spawned again starts a new life).
#pragma once

#include "core/section_replay.h"
#include "motion_blend.hpp"

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace z3d::app {

// Guest addresses and offsets from the manifest's "interpolation" table.
struct SoftSpriteAddresses {
  uint32_t head; // the list's first and last sentinel records, globals
  uint32_t tail;
  uint32_t next; // offsets in a record
  uint32_t type;
  uint32_t life;
  uint32_t update;
  uint32_t vector;
  uint32_t position;
  // Pairs of a type and the offset of an s16 reg its update works out for the draw.
  std::vector<uint32_t> blendedRegs;
};

class SoftSpriteTrack {
public:
  explicit SoftSpriteTrack(SoftSpriteAddresses addresses);

  // Takes the effects in use at the section's start.
  void sample(Core::SectionReplay &replay);
  struct Counts {
    uint64_t paired = 0;
    uint64_t unpaired = 0;
  };
  // The paired effects a fraction `t` of the way from the previous tick.
  Counts inputs(float t, std::vector<Core::SectionReplay::Input> &out) const;

private:
  static constexpr std::size_t kMaxRegs = 4;
  struct Sample {
    uint8_t type = 0;
    int16_t life = 0;
    uint32_t update = 0;
    Vec3 vector{};
    Vec3 position{};
    std::array<int16_t, kMaxRegs> regs{};
  };

  SoftSpriteAddresses addresses_;
  // Each type's blended reg offsets.
  std::unordered_map<uint8_t, std::vector<uint32_t>> regs_;
  std::unordered_map<uint32_t, Sample> previous_;
  std::unordered_map<uint32_t, Sample> current_;
};

} // namespace z3d::app
