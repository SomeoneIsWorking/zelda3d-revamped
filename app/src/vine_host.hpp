// Climbing vine walls drawn by the core's renderer (docs/plans/3d-vegetation.md, the core's
// video_core/vines.h) in the player's style (the patch's climbing_vines option, which the patch
// hands on in the link block's vine_style): when the link block names a scene, that style's
// instances from the install's romfs (romfs/vines/<style>/<scene>.bin) go to the renderer, drawn at
// its marker's draws. The tubes draw over the card cleared to bark: the pack's variant
// kTubeTextureVariant stands in for its painting while they are chosen; the ivy over the card
// cleared to nothing (an opaque card's climbable patch to its plain wall), kIvyTextureVariant.
#pragma once

#include "emulator.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace VideoCore {
struct VineScene;
} // namespace VideoCore

namespace z3d::app {

// The patch's vine_style values, the option's choices in order.
enum class VineStyle : uint8_t {
  // The pack's card alone, its joins fixed by the install: nothing drawn.
  Card = 0,
  // The card's painting inflated (tools/z3dmods/vine_walls.py).
  Relief = 1,
  // Designed bark vines (tools/z3dmods/vine_tubes.py) over the card cleared to bark.
  Tubes = 2,
  // Leafy ivy over the card cleared away: nothing drawn here, the ivy is the lawn's
  // (lawn_host.hpp).
  Ivy = 3,
};

// The pack's variant that clears the climbing cards' painted vines to bark (variants/<name>/).
inline constexpr const char *kTubeTextureVariant = "vines-tubes";
// The pack's variant that hides the climbing cards' painted vines under the ivy
// (tools/z3dmods/ivy.py).
inline constexpr const char *kIvyTextureVariant = "vines-ivy";

class VineHost {
public:
  // Without the vines' fields in the manifest's "link" there are no vines.
  VineHost(Emulator &emulator, const std::filesystem::path &manifest);
  ~VineHost();
  VineHost(const VineHost &) = delete;
  VineHost &operator=(const VineHost &) = delete;
  VineHost(VineHost &&) = delete;
  VineHost &operator=(VineHost &&) = delete;

private:
  void update();
  // The scene's vines drawn at marker_'s draws; none when the install made it none.
  [[nodiscard]] std::shared_ptr<const VideoCore::VineScene> load(VineStyle style, uint16_t scene) const;

  Emulator &emulator_;
  std::filesystem::path folder_;
  uint32_t sceneField_ = 0;
  uint32_t markerField_ = 0;
  uint32_t styleField_ = 0;
  uint32_t playerField_ = 0;
  bool linked_ = false;
  uint16_t scene_ = 0;
  VineStyle style_ = VineStyle::Card;
  uint32_t marker_ = 0;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
