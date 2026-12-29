// Small rules of the N64 game this one changed: ice arrows freeze any water, Stone Tower's blocks
// come as fast as they go, owl statues open to the sword, the rail lifts run without Link on them,
// the fourth heart piece has the heart container's fanfare, Captain Keeta walks as fast as he did,
// the Swordsman's School lets Link out while he trains, and no water sparkles.
#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's own, from hooks.s.
void hitWaterGame(void *arrow, void *play);
void updateTowerBlockGame(void *block, void *play);
int32_t idleOwlStatueGame(void *statue, void *play);
int32_t stepGetItemGame(void *play, void *link);
void chaseKeetaGame(void *keeta, void *play);
void idleDoorGame(void *door, void *play);

namespace {

// The game passes floats in VFP registers; the patch is built softfp.
// NOLINTNEXTLINE(modernize-use-using): only a typedef takes the calling convention.
typedef void *(*SpawnFn)(void *actors, void *play, int32_t id, float x, float y, float z,
                         int32_t rotX, int32_t rotY, int32_t rotZ, int32_t params, int32_t space)
    __attribute__((pcs("aapcs-vfp")));
// NOLINTNEXTLINE(modernize-use-using)
typedef int32_t (*SurfaceFn)(void *play, void *collision, float x, float z, float *surface,
                             void **box) __attribute__((pcs("aapcs-vfp")));
using FanfareFn = void (*)(uint32_t sequence, int32_t when);

struct Vec {
  float x;
  float y;
  float z;
};

Vec vecAt(const void *actor, uint32_t offset) {
  return {guest::read<float>(actor, offset), guest::read<float>(actor, offset + 4),
          guest::read<float>(actor, offset + 8)};
}

inline constexpr uint32_t kHeartPieces = 0xFU << kQuestHeartPiecesShift;
inline constexpr uint32_t kThreePieces = 3U << kQuestHeartPiecesShift;

} // namespace

// EnArrow_HitWater, overridden (hooks.s). The game makes the floe in Gyorg's room alone, elsewhere
// at its sparkling places; Actor_Spawn makes none where the room has no floe to show.
void hitWater(void *arrow, void *play) {
  const bool ice = guest::read<int16_t>(arrow, kArrowType) == kArrowTypeIce;
  const bool wet = (guest::read<uint16_t>(arrow, kActorBgcheckFlags) & kBgcheckInWater) != 0;
  hitWaterGame(arrow, play);
  if (!ice || wet || (guest::read<uint16_t>(arrow, kActorBgcheckFlags) & kBgcheckInWater) == 0 ||
      guest::read<int16_t>(arrow, kArrowType) != kArrowTypeIce ||
      guest::read<int32_t>(kCommonData + kCommonEntrance) == kEntranceGyorg) {
    return;
  }
  const Vec end = vecAt(arrow, kActorWorld);
  const Vec start = vecAt(arrow, kActorHome);
  float surface = end.y;
  void *box = nullptr;
  if (guest::function<SurfaceFn>(kWaterBoxGetSurface)(
          play, static_cast<uint8_t *>(play) + kPlayCollision, end.x, end.z, &surface, &box) == 0 ||
      start.y == end.y) {
    return;
  }
  // Where the arrow went in, as the game's own floe and splash.
  const float share = (surface - start.y) / (end.y - start.y);
  guest::function<SpawnFn>(kActorSpawn)(static_cast<uint8_t *>(play) + kPlayActorCtx, play,
                                        kActorBgIcefloe, start.x + (end.x - start.x) * share,
                                        surface, start.z + (end.z - start.z) * share, 0, 0, 0,
                                        kIcefloeTicks, 1);
}

// BgF40Block_Update, overridden (hooks.s).
void updateTowerBlock(void *block, void *play) {
  updateTowerBlockGame(block, play);
  if (guest::read<float>(block, kActorSpeed) == kStoneTowerBlockSpeedOut) {
    guest::write<float>(block, kActorSpeed, kStoneTowerBlockSpeedBack);
  }
}

// ObjWarpstone_ClosedIdle, overridden (hooks.s).
int32_t idleOwlStatue(void *statue, void *play) {
  const int32_t result = idleOwlStatueGame(statue, play);
  // No text of its own yet: not opened, and no feather statue. Not while a song still ends.
  if (guest::read<uint16_t>(statue, kActorTextId) != 0 ||
      (guest::read<uint8_t>(statue, kWarpstoneColliderHits) & kColliderHit) == 0 ||
      !inPlainPlay(play)) {
    return result;
  }
  guest::write<uint32_t>(statue, kWarpstoneAction, kObjWarpstoneBeginOpening);
  return 1;
}

// ObjRaillift_WaitForPlayer, overridden (hooks.s) for good.
void runLift(void *lift) {
  guest::write<uint32_t>(lift, kRailliftAction, kObjRailliftMove);
}

// Player_StepGetItem, overridden (hooks.s): it looks for four pieces after they became a heart.
int32_t stepGetItem(void *play, void *link) {
  const bool fourth = guest::read<int16_t>(link, kPlayerGetItem) == kGiHeartPiece &&
                      guest::read<uint8_t>(link, kPlayerGetItemStarted) == 0 &&
                      (guest::read<uint32_t>(kCommonData + kCommonSave + kSaveQuestItems) &
                       kHeartPieces) == kThreePieces;
  const int32_t result = stepGetItemGame(play, link);
  if (fourth) {
    guest::function<FanfareFn>(kAudioPlayFanfare)(kFanfareHeartContainer, kFanfareNow);
  }
  return result;
}

// EnBsb_Chase, overridden (hooks.s).
void chaseKeeta(void *keeta, void *play) {
  chaseKeetaGame(keeta, play);
  if (guest::read<float>(keeta, kActorSpeed) == kEnBsbChaseSpeed) {
    guest::write<float>(keeta, kActorSpeed, kEnBsbChaseSpeedN64);
  }
}

// EnDoor_Idle, overridden (hooks.s): the school's door is an open one while the training is on, and
// the training is over once the door opens.
void idleDoor(void *door, void *play) {
  constexpr uintptr_t kTraining = kCommonData + kCommonWeekEvents + kWeekEventSwordTraining;
  const auto events = guest::read<uint8_t>(kTraining);
  const bool training = guest::read<int16_t>(play, kPlaySceneNum) == kSceneSwordsman &&
                        (events & kWeekEventSwordTrainingBit) != 0;
  if (!training) {
    idleDoorGame(door, play);
    return;
  }
  const auto action = guest::read<uint32_t>(door, kEnDoorAction);
  guest::write<uint8_t>(kTraining, events & ~kWeekEventSwordTrainingBit);
  idleDoorGame(door, play);
  if (guest::read<uint32_t>(door, kEnDoorAction) == action) {
    guest::write<uint8_t>(kTraining, guest::read<uint8_t>(kTraining) | kWeekEventSwordTrainingBit);
  }
}

// EnSeaIcepoint_Draw, overridden (hooks.s): the sparkles that marked the water ice arrows froze.
void drawIcePoint(void * /*actor*/, void * /*play*/) {
}

} // namespace z3dmods::mm3d
