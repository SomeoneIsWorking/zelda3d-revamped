// Pushing blocks: ObjOshihiki_Push overridden at the game's pace or, with the option, twice as
// fast, and Player_Action_PushBlock keeping Link up with it (decomp/oot3d docs/player.md).
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Player_Action_PushBlock, from hooks.s.
void pushBlockGame(void *player, void *play);
// The game's BgSpot15Rrbox_Push, from hooks.s.
void pushCrateGame(void *crate, void *play);

namespace {

typedef int32_t (*StepToFn)(float *value, float target, float step) __attribute__((pcs("aapcs-vfp")));
typedef int32_t (*CheckWallFn)(void *play, int32_t yaw, void *block, float direction)
    __attribute__((pcs("aapcs-vfp")));
using ActorFn = void (*)(void *actor, void *play);
using SoundFn = void (*)(void *actor, uint32_t sfx);

inline constexpr int32_t kFastScale = 2;
inline constexpr float kMovedBelowFloor = -0.001F;
inline constexpr uint32_t kPosX = 0;
inline constexpr uint32_t kPosY = 4;
inline constexpr uint32_t kPosZ = 8;

// How fast a push goes: speed gained a frame, top speed, and frames before the next push.
struct PushPace {
  float accel;
  float speed;
  int16_t pause;
};

inline constexpr PushPace kGamePace = {kPushBlockAccel, kPushBlockSpeed, kPushBlockPause};
inline constexpr PushPace kFastPace = {kPushBlockAccel * kFastScale, kPushBlockSpeed * kFastScale,
                                       kPushBlockPause / kFastScale};

bool fastPush() {
  return options().fasterPush != 0;
}

// Pulls keep the game's pace: Link's pull animation sets how fast he backs away.
const PushPace &paceOf(void *block) {
  return fastPush() && guest::read<float>(block, kOshihikiDirection) >= 0.0F ? kFastPace : kGamePace;
}

void addFlags(void *block, uint16_t flags) {
  guest::write<uint16_t>(block, kOshihikiStateFlags,
                         guest::read<uint16_t>(block, kOshihikiStateFlags) | flags);
}

// The block's push ends: the player lets go and the push's state is cleared.
void release(void *block, void *play) {
  auto *player = reinterpret_cast<void *>(playerOf(play));
  guest::write<uint32_t>(player, kPlayerStateFlags2,
                         guest::read<uint32_t>(player, kPlayerStateFlags2) &
                             ~static_cast<uint32_t>(kPlayerState2MovingDynapoly));
  guest::write<float>(block, kDynaPushForce, 0.0F);
  guest::write<float>(block, kOshihikiPushDist, 0.0F);
  guest::write<float>(block, kOshihikiPushSpeed, 0.0F);
}

void settleHome(void *block) {
  guest::write<float>(block, kActorHome + kPosX, guest::read<float>(block, kActorWorld + kPosX));
  guest::write<float>(block, kActorHome + kPosZ, guest::read<float>(block, kActorWorld + kPosZ));
}

} // namespace

// ObjOshihiki_Push as the game has it (0x3BD348), the pace from paceOf.
void pushBlock(void *block, void *play) {
  const PushPace &pace = paceOf(block);
  addFlags(block, kPushBlockPush);
  const float speed = guest::read<float>(block, kOshihikiPushSpeed) + pace.accel;
  guest::write<float>(block, kOshihikiPushSpeed, speed > pace.speed ? pace.speed : speed);
  auto *dist = reinterpret_cast<float *>(static_cast<uint8_t *>(block) + kOshihikiPushDist);
  const bool arrived = guest::function<StepToFn>(kMathStepToF)(
                           dist, kPushBlockDistance, guest::read<float>(block, kOshihikiPushSpeed)) != 0;
  const float sign = guest::read<float>(block, kOshihikiDirection) >= 0.0F ? 1.0F : -1.0F;
  const float moved = *dist * sign;
  guest::write<float>(block, kActorWorld + kPosX, guest::read<float>(block, kActorHome + kPosX) +
                                                     moved * guest::read<float>(block, kOshihikiYawSin));
  guest::write<float>(block, kActorWorld + kPosZ, guest::read<float>(block, kActorHome + kPosZ) +
                                                     moved * guest::read<float>(block, kOshihikiYawCos));
  guest::function<ActorFn>(kObjOshihikiCheckFloor)(block, play);
  const float floor = guest::read<float>(block, kActorFloorHeight);
  if (floor - guest::read<float>(block, kActorWorld + kPosY) < kMovedBelowFloor) {
    settleHome(block);
    release(block, play);
    guest::function<ActorFn>(kObjOshihikiSetupFall)(block, play);
  } else {
    guest::write<float>(block, kActorWorld + kPosY, floor);
    if (arrived) {
      if (guest::function<CheckWallFn>(kObjOshihikiCheckWall)(
              play, guest::read<int16_t>(block, kDynaPushYaw), block,
              guest::read<float>(block, kDynaPushForce)) != 0) {
        guest::function<SoundFn>(kAudioPlayActorSound2)(block, kPushBlockSfxBound);
      }
      settleHome(block);
      release(block, play);
      guest::write<int16_t>(block, kOshihikiTimer, pace.pause);
      const int16_t highest = guest::read<int16_t>(block, kOshihikiHighestFloor);
      const int32_t floorBg =
          guest::read<int32_t>(block, kOshihikiFloorBgIds + highest * sizeof(int32_t));
      guest::function<ActorFn>(floorBg == kBgCheckScene ? kObjOshihikiSetupOnScene
                                                        : kObjOshihikiSetupOnActor)(block, play);
    }
  }
  guest::function<SoundFn>(kAudioPlayActorSound2)(block, kPushBlockSfxSlide);
}

// BgSpot15Rrbox_Push, Hyrule Castle's crates: with the option the game's own step runs twice a frame
// while the push goes on, and the wait after it is half as long.
void pushCrate(void *crate, void *play) {
  const auto pushing = guest::read<uint32_t>(crate, kRrboxActionFunc);
  pushCrateGame(crate, play);
  if (!fastPush() || guest::read<float>(crate, kRrboxDirection) < 0.0F) {
    return;
  }
  for (int32_t step = 1; step < kFastScale && guest::read<uint32_t>(crate, kRrboxActionFunc) == pushing; ++step) {
    pushCrateGame(crate, play);
  }
  if (guest::read<int16_t>(crate, kRrboxTimer) == kRrboxPushPause) {
    guest::write<int16_t>(crate, kRrboxTimer, kRrboxPushPause / kFastScale);
  }
}

// Player_Action_PushBlock, then Link walks with a fast block as he does with the game's.
void pushBlockPlayer(void *player, void *play) {
  pushBlockGame(player, play);
  if (fastPush() &&
      (guest::read<uint32_t>(player, kPlayerStateFlags2) & kPlayerState2MovingDynapoly) != 0) {
    guest::write<float>(player, kPlayerXzSpeed, kPlayerPushSpeed * kFastScale);
  }
}

} // namespace z3dmods::oot3d
