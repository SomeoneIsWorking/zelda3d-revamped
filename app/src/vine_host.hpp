// Climbing vine walls drawn by the core's renderer (docs/plans/3d-vegetation.md, the core's
// video_core/vines.h): when the patch's link block names a scene, its vines' segments from the
// install's romfs go to the renderer, drawn at the vines' marker's draws.
#pragma once

#include "emulator.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace VideoCore {
struct VineScene;
} // namespace VideoCore

namespace z3d::app {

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
  [[nodiscard]] std::shared_ptr<const VideoCore::VineScene> load(uint16_t scene) const;

  Emulator &emulator_;
  std::filesystem::path folder_;
  uint32_t sceneField_ = 0;
  uint32_t markerField_ = 0;
  bool linked_ = false;
  uint16_t scene_ = 0;
  uint32_t marker_ = 0;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
