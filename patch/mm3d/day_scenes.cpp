// Dawn and nightfall without their scenes, when the player turns them off: the one who turns night
// into day (En_Test4, decomp docs/actors.md "Day and night") starts as in a place that has none, and
// the clock goes on where Link stands. The last dawn stays.
#include "../common/guest.hpp"
#include "options.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// In place of EnTest4_Init's read of Actor.csId (hooks.s).
int32_t daySceneId(const void *actor) {
  constexpr int32_t kNone = -1;
  return options().dayScenes != 0 ? guest::read<int8_t>(actor, kActorCsId) : kNone;
}

} // namespace z3dmods::mm3d
