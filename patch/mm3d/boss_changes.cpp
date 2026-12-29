// The four bosses' fights, shorter where the game drags them out and without the endless guard
// (docs/plans/mm3d-single-screen.md "The bosses"): Odolwa and Goht have less health, Gyorg takes
// two stuns a phase, and Twinmold two stuns each, its hits not forgotten when it burrows. The
// eyeballs this game gave the first three are not shown.
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// The game's own, from hooks.s.
void initOdolwaGame(void *odolwa, void *play);
void guardOdolwaGame(void *odolwa, void *play);
void initGohtGame(void *goht, void *play);
void initGyorgGame(void *gyorg, void *play);
void startGyorgSecondPhaseGame(void *gyorg, void *play);
void stepTwinmoldGame(void *worm, void *play);

namespace {

// Healths in the game's units: a stun takes 5 of Odolwa's and 3 to 6 of Goht's and Gyorg's.
inline constexpr int8_t kOdolwaHealth = 10;
inline constexpr int8_t kGohtHealth = 12;
inline constexpr int8_t kGyorgHealth = 15;
inline constexpr int8_t kGyorgSecondHealth = 6;
// Each worm's health is 12.
inline constexpr int32_t kTwinmoldStunDamage = 6;

inline constexpr uint32_t kGuardTicks = 30; // a second
inline constexpr uint32_t kGuardRest = 60;

void setHealth(void *actor, int8_t from, int8_t to) {
  // The init of a boss already beaten makes the warp and no fight: its health is not `from`.
  if (guest::read<int8_t>(actor, kActorHealth) == from) {
    guest::write<int8_t>(actor, kActorHealth, to);
  }
}

using MeshFn = void (*)(void *model, int32_t mesh);

// Leaves meshes of a boss's model out of its draws. Its init makes no model once it is beaten.
template <size_t kCount>
void hideMeshes(void *actor, uint32_t skelAnime, const uint8_t (&meshes)[kCount]) {
  auto *model = guest::read<void *>(actor, skelAnime + kSkelAnimeModel);
  if (model == nullptr) {
    return;
  }
  for (const uint8_t mesh : meshes) {
    guest::function<MeshFn>(kModelHideMesh)(model, mesh);
  }
}

inline constexpr uint8_t kOdolwaEye[] = {kBoss01MeshEyeGlow, kBoss01MeshEye, kBoss01MeshEyelid};
inline constexpr uint8_t kGohtEye[] = {kBossHakuginMeshEyeSocket, kBossHakuginMeshEye,
                                       kBossHakuginMeshEyeLens};
inline constexpr uint8_t kGyorgEye[] = {kBoss03MeshEye, kBoss03MeshEyeLens};

// Odolwa's guard: how long he has kept it, across the swings that renew it.
class Guard {
public:
  // Whether it has lasted too long.
  bool tick(uint32_t now) {
    if (now < last_ || now - last_ > kGuardRest) {
      held_ = 0;
    }
    last_ = now;
    ++held_;
    return held_ > kGuardTicks;
  }

private:
  uint32_t last_ = 0;
  uint32_t held_ = 0;
};

constinit Guard guard;

} // namespace

// Boss01_Init, overridden (hooks.s).
void initOdolwa(void *odolwa, void *play) {
  initOdolwaGame(odolwa, play);
  // His bugs and fires are the same actor, with a health of their own and no such model.
  if (guest::read<int8_t>(odolwa, kActorHealth) == kBoss01Health) {
    hideMeshes(odolwa, kBoss01SkelAnime, kOdolwaEye);
  }
  setHealth(odolwa, kBoss01Health, kOdolwaHealth);
}

// Boss01_Guard, overridden (hooks.s): every swing at the guard renews it and no hit counts, so it
// never ends for a player who keeps swinging. After a while hits get through.
void guardOdolwa(void *odolwa, void *play) {
  guardOdolwaGame(odolwa, play);
  if (guard.tick(guest::read<uint32_t>(play, kPlayFrames))) {
    guest::write<uint8_t>(odolwa, kBoss01MayBlock, 0);
    guest::write<int16_t>(odolwa, kBoss01Untouchable, 0);
  }
}

// BossHakugin_Init, overridden (hooks.s).
void initGoht(void *goht, void *play) {
  initGohtGame(goht, play);
  hideMeshes(goht, kBossHakuginSkelAnime, kGohtEye);
  setHealth(goht, kBossHakuginHealth, kGohtHealth);
}

// Boss03_Init, overridden (hooks.s).
void initGyorg(void *gyorg, void *play) {
  initGyorgGame(gyorg, play);
  hideMeshes(gyorg, kBoss03SkelAnime, kGyorgEye);
  setHealth(gyorg, kBoss03Health, kGyorgHealth);
}

// Boss03_SecondPhaseScene, overridden (hooks.s).
void startGyorgSecondPhase(void *gyorg, void *play) {
  const uint32_t before = guest::read<uint16_t>(gyorg, kBoss03Flags) & kBoss03SecondPhase;
  startGyorgSecondPhaseGame(gyorg, play);
  if (before == 0 && (guest::read<uint16_t>(gyorg, kBoss03Flags) & kBoss03SecondPhase) != 0 &&
      guest::read<int8_t>(gyorg, kActorHealth) > kGyorgSecondHealth) {
    guest::write<int8_t>(gyorg, kActorHealth, kGyorgSecondHealth);
  }
}

// Boss02_Step, overridden (hooks.s): the game counts a worm's hits from the start again when it
// burrows; a hit is only taken off by a hit here. A stun leaves the count at BOSS02_HITS from 0.
void stepTwinmold(void *worm, void *play) {
  guest::write<int32_t>(kBoss02Values + kBoss02ValueStunDamage, kTwinmoldStunDamage);
  const auto before = guest::read<int32_t>(worm, kBoss02HitsToStun);
  stepTwinmoldGame(worm, play);
  if (before > 0 && before < kBoss02Hits &&
      guest::read<int32_t>(worm, kBoss02HitsToStun) == kBoss02Hits) {
    guest::write<int32_t>(worm, kBoss02HitsToStun, before);
  }
}

} // namespace z3dmods::mm3d
