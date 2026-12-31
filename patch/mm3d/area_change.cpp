// The ways between areas, shortened (docs/plans/0176-area-changes.md): MM3D's layout for the shared
// part.
#include "../common/area_change.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

namespace {

struct Game {
  static constexpr uint32_t kTransition = kPlayTransition;
  static constexpr uint32_t kTransitionMode = kPlayTransitionMode;
  static constexpr uint32_t kUpdate = kTransitionUpdate;
  static constexpr uint32_t kIsDone = kTransitionIsDone;
  static constexpr uint32_t kRunning = kPlayRunning;

  static bool inScript(const void *play) {
    return guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0;
  }

  // What Play_UpdateTransition passes.
  static constexpr int32_t rate() {
    return 2;
  }
};

} // namespace

void beforeAreaChange(void *play) {
  AreaChange<Game>::before(play, options().fasterAreaChanges != 0);
}

void afterAreaChange(void *play) {
  AreaChange<Game>::after(play, options().fasterAreaChanges != 0);
}

} // namespace z3dmods::mm3d
