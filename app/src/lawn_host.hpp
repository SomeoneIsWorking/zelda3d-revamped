// Lawn grass and ivy drawn by the core's renderer (docs/plans/3d-vegetation.md, the core's
// video_core/lawn.h): when the patch's link block names a scene, its tufts and its ivy from the
// install's romfs go to the renderer, and the markers' draws read the camera, ticks and trail the
// patch wrote for them.
#pragma once

#include "emulator.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace VideoCore {
struct LawnScene;
struct LawnView;
} // namespace VideoCore

namespace z3d::app {

class LawnHost {
public:
  // Without the lawn's fields in the manifest's "link" there is no lawn.
  LawnHost(Emulator &emulator, const std::filesystem::path &manifest);
  ~LawnHost();
  LawnHost(const LawnHost &) = delete;
  LawnHost &operator=(const LawnHost &) = delete;
  LawnHost(LawnHost &&) = delete;
  LawnHost &operator=(LawnHost &&) = delete;

private:
  // Guest addresses of the block's lawn fields.
  struct Layout {
    uint32_t scene = 0;
    uint32_t marker = 0;
    uint32_t ticks = 0;
    uint32_t eye = 0;
    uint32_t at = 0;
    uint32_t trail = 0;
    // 0 for a patch without ivy.
    uint32_t ivy = 0;
  };

  void update();
  // The scene's lawn drawn at marker_'s draws; none when the install made it no lawn.
  [[nodiscard]] std::shared_ptr<const VideoCore::LawnScene> load(uint16_t scene) const;
  // The scene's ivy drawn at ivy_'s draws; none when the install made it no ivy.
  [[nodiscard]] std::shared_ptr<const VideoCore::LawnScene> loadIvy(uint16_t scene) const;
  [[nodiscard]] VideoCore::LawnView view() const;
  void show(std::shared_ptr<const VideoCore::LawnScene> scene);
  void showIvy(std::shared_ptr<const VideoCore::LawnScene> scene);

  Emulator &emulator_;
  std::filesystem::path folder_;
  std::filesystem::path ivyFolder_;
  Layout layout_;
  bool linked_ = false;
  uint16_t scene_ = 0;
  uint32_t marker_ = 0;
  uint32_t ivy_ = 0;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
