#include "area_load.hpp"

#include "core_settings.hpp"
#include "link_fields.hpp"

#include "common/settings.h"

#include <lucent/log.h>

#include <array>

namespace z3d::app {
namespace {

// A play state can also end in one the patch does not see, such as the file select screen: past
// this many frames it is no area's load, and the console's time holds again.
constexpr uint32_t kLongestLoad = 600;
// The patch's AreaLoading (patch/common/area_change.hpp) that keeps the last picture up.
constexpr uint8_t kLoadingHeld = 2;

} // namespace

AreaLoad::AreaLoad(Emulator &emulator, const std::filesystem::path &manifest, bool unpaced)
    : emulator_(emulator), unpaced_(unpaced) {
  const auto link = LinkFields::read(manifest);
  if (!link || !link->has("loading")) {
    return;
  }
  field_ = link->at("loading");
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

AreaLoad::~AreaLoad() {
  hold(false);
  pace(true);
}

void AreaLoad::hold(bool held) {
  if (held != held_) {
    held_ = held;
    Settings::values.present_to_window = !held;
  }
}

void AreaLoad::pace(bool realTime) const {
  if (!unpaced_) {
    setRealTimePacing(realTime);
  }
}

void AreaLoad::update() {
  std::array<uint8_t, 1> loading{};
  // A process without the patch's pages (a game still booting) loads no area.
  if (!emulator_.read(field_, loading)) {
    loading = {};
  }
  hold(loading[0] == kLoadingHeld && frames_ < kLongestLoad);
  if (loading[0] == 0) {
    if (frames_ != 0) {
      const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now() - begun_);
      lucent::info("z3d", "an area loaded in {} ms, {} frames of the console's", took.count(),
                   frames_);
      frames_ = 0;
      pace(true);
    }
    return;
  }
  if (frames_ == 0) {
    begun_ = std::chrono::steady_clock::now();
    pace(false);
  }
  ++frames_;
  if (frames_ == kLongestLoad) {
    pace(true);
  }
}

} // namespace z3d::app
