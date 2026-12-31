// An area's load at the machine's speed (docs/plans/0176-area-changes.md): while the patch says the
// next area loads (the link block's loading), nothing of it is seen or heard, so the emulation does
// not keep the console's time. A walk through town keeps the last picture on the window meanwhile.
// Each load is logged with what it took.
#pragma once

#include "emulator.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>

namespace z3d::app {

class AreaLoad {
public:
  // Unpaced runs are left as they are; without the field in the manifest's "link" nothing changes.
  AreaLoad(Emulator &emulator, const std::filesystem::path &manifest, bool unpaced);
  ~AreaLoad();
  AreaLoad(const AreaLoad &) = delete;
  AreaLoad &operator=(const AreaLoad &) = delete;
  AreaLoad(AreaLoad &&) = delete;
  AreaLoad &operator=(AreaLoad &&) = delete;

private:
  void update();
  void pace(bool realTime) const;
  void hold(bool held);

  Emulator &emulator_;
  uint32_t field_ = 0;
  bool unpaced_;
  // The window keeps the last picture.
  bool held_ = false;
  // The console's frame the load began in, none outside one. An observer runs many times a frame.
  std::optional<uint64_t> from_;
  std::chrono::steady_clock::time_point begun_;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
