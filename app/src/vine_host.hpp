// The climbing vine walls in the player's style (docs/plans/3d-vegetation.md; the patch's
// climbing_vines option, which the patch hands on in the link block's vine_style): the pack's card
// alone, or ivy over the card (drawn by the lawn's pass, lawn_host.hpp) with the card's painting
// hidden: the pack's variant kIvyTextureVariant stands in for it while ivy is chosen, the card
// cleared to nothing (an opaque card's climbable patch to the wall beside it).
#pragma once

#include "emulator.hpp"

#include <cstdint>
#include <filesystem>

namespace z3d::app {

// The patch's vine_style values, the option's choices in order.
enum class VineStyle : uint8_t {
  // The pack's card alone, its joins fixed by the install.
  Card = 0,
  // Leafy ivy over the card cleared away (app/setup/vegetation/ivy.hpp).
  Ivy = 1,
};

// The pack's variant that hides the climbing cards' painted vines under the ivy
// (app/setup/vegetation/ivy.hpp).
inline constexpr const char *kIvyTextureVariant = "vines-ivy";

class VineHost {
public:
  // Without the vines' field in the manifest's "link" the card shows alone.
  VineHost(Emulator &emulator, const std::filesystem::path &manifest);
  ~VineHost();
  VineHost(const VineHost &) = delete;
  VineHost &operator=(const VineHost &) = delete;
  VineHost(VineHost &&) = delete;
  VineHost &operator=(VineHost &&) = delete;

private:
  void update();

  Emulator &emulator_;
  uint32_t styleField_ = 0;
  bool linked_ = false;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
