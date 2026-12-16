// The people of a scene seen from as far as the scene is: the game draws (and runs) an actor only
// while its projected depth is within its uncull zone, 1000 forward plus 350 for most, so Kokiri
// Forest's Kokiri appeared 1350 units ahead of the camera (docs/issues/oot3d-actors-appear-late.md).
// Every NPC's zone reaches kReach forward before the game's update culls them. In Kokiri Forest
// and the Lost Woods the Kokiri also fade themselves out past 400 units from the player
// (EnKo.appearDist, decomp z3Dactor.hpp); theirs reaches kReach too.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

// Kokiri Forest is about 3000 units across; this sees from one end to the other.
inline constexpr float kReach = 4000.0F;

} // namespace

void updateActorReach(void *play) {
  const int16_t scene = guest::read<int16_t>(play, kPlaySceneNum);
  const bool kokiriFade = scene == kSceneKokiriForest || scene == kSceneLostWoods;
  for (auto actor = guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                                     kActorCatNpc * kActorListEntrySize + kActorListHead);
       actor != 0; actor = guest::read<uintptr_t>(actor + kActorNext)) {
    auto *npc = reinterpret_cast<void *>(actor);
    if (guest::read<float>(npc, kActorUncullZoneForward) < kReach) {
      guest::write<float>(npc, kActorUncullZoneForward, kReach);
    }
    if (kokiriFade && guest::read<int16_t>(npc, kActorId) == kActorEnKo &&
        guest::read<float>(npc, kEnKoAppearDist) < kReach) {
      guest::write<float>(npc, kEnKoAppearDist, kReach);
    }
  }
}

} // namespace z3dmods::oot3d
