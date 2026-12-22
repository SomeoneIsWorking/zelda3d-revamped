// The light track of frame interpolation (docs/plans/replay-interpolation.md): the lights the
// play state's light list holds, blended between two ticks: a point light's position, colour and
// radius (a torch's flicker, set in its actor's update), and a directional light's direction and
// colour (the sun and moon), which lie in the same bytes. A light pairs by its info's address and
// type while the list holds it in both ticks.
#pragma once

#include "core/section_replay.h"
#include "motion_blend.hpp"

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace z3d::app {

// Guest addresses and offsets from the manifest's "interpolation" table.
struct LightAddresses {
  uint32_t play; // the global holding the play state's pointer
  uint32_t list; // offset in the play state of the list's first node
  uint32_t info; // offsets in a node
  uint32_t next;
  uint32_t type; // offsets in a light's info
  uint32_t position;
  uint32_t color;
  uint32_t radius;
  uint32_t directional; // the type of a directional light
  uint32_t direction;   // offsets in its info
  uint32_t directionalColor;
};

class LightTrack {
public:
  explicit LightTrack(const LightAddresses &addresses) : addresses_(addresses) {
  }

  // Takes the lights the list holds at the section's start; another play state pairs none.
  void sample(Core::SectionReplay &replay);
  struct Counts {
    uint64_t paired = 0;
    uint64_t unpaired = 0;
  };
  // The paired lights a fraction `t` of the way from the previous tick.
  Counts inputs(float t, std::vector<Core::SectionReplay::Input> &out) const;

private:
  struct Sample {
    uint8_t type = 0;
    Vec3 position{};
    std::array<int8_t, 3> direction{};
    std::array<uint8_t, 3> color{};
    int16_t radius = 0;
  };

  [[nodiscard]] Sample read(Core::SectionReplay &replay, uint32_t info) const;

  LightAddresses addresses_;
  uint32_t play_ = 0;
  std::unordered_map<uint32_t, Sample> previous_;
  std::unordered_map<uint32_t, Sample> current_;
};

} // namespace z3d::app
