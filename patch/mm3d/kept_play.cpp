// The play under way kept over a boot of the game, for an option the game reads as it boots
// (app/src/kept_play.hpp): the file as a statue's save makes it, never on the card, with where Link
// stands and what of the play the file does not hold. The title of the next boot loads that through
// file select's own load of a file, in place of the card's, and starts it there. RE: decomp/mm3d
// docs/save.md.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using SaveAtStatueFn = void (*)(void *play, uint16_t entrance);

// What the file does not hold, in the link block's kept_place.
struct KeptPlace {
  uint32_t place[kRespawnDataSize / sizeof(uint32_t)];
  uint32_t respawn[kRespawnCount * kRespawnDataSize / sizeof(uint32_t)];
  int32_t file;
};
static_assert(sizeof(KeptPlace) <= sizeof(SlotLink::kept_place));

constexpr uintptr_t kRespawns = kCommonData + kCommonRespawn;

void copy(uintptr_t to, uintptr_t from, uint32_t size) {
  for (uint32_t at = 0; at < size; at += sizeof(uint32_t)) {
    guest::write<uint32_t>(to + at, guest::read<uint32_t>(from + at));
  }
}

uintptr_t keptPlace() {
  return reinterpret_cast<uintptr_t>(slotLink().kept_place);
}

uintptr_t respawnPoint(int32_t mode) {
  return kRespawns + mode * kRespawnDataSize;
}

// The play state's own copy of the file it writes.
uintptr_t fileBuffer(const void *play) {
  return guest::read<uint32_t>(play, kPlaySaveWriter + kSaveWriterBuffer);
}

uint16_t entranceNow() {
  return static_cast<uint16_t>(guest::read<uint32_t>(kCommonData + kCommonEntrance) &
                               ~kEntranceLayerMask);
}

// A boss's fight and a game against the clock start over; the moon's own count goes by the day.
bool keepable(const void *play) {
  switch (guest::read<int16_t>(play, kPlaySceneNum)) {
  case kSceneOdolwa:
  case kSceneGoht:
  case kSceneGyorg:
  case kSceneTwinmold:
  case kSceneMajora:
    return false;
  default:
    break;
  }
  for (uint32_t timer = 0; timer < kTimerCount; ++timer) {
    if (timer != kTimerMoonCrash &&
        guest::read<uint8_t>(kCommonData + kCommonTimerStates + timer) != 0) {
      return false;
    }
  }
  return guest::read<uint16_t>(kCommonData + kCommonMinigameStatus) != kMinigameStatusActive;
}

// Where Link stands, else the point a void out in this room returns him to; false for neither.
bool placeOf(const void *play, uintptr_t place) {
  const void *link = playerOf(play);
  const uintptr_t down = respawnPoint(kRespawnModeDown);
  copy(place, down, kRespawnDataSize);
  if ((guest::read<uint16_t>(link, kActorBgcheckFlags) & kBgcheckOnGround) != 0) {
    for (uint32_t axis = 0; axis < 3; ++axis) {
      guest::write<float>(place + kRespawnPos + axis * sizeof(float),
                          guest::read<float>(link, kActorWorld + axis * sizeof(float)));
    }
    guest::write<int16_t>(place + kRespawnYaw,
                          guest::read<int16_t>(link, kActorShape + sizeof(int16_t)));
    guest::write<uint8_t>(place + kRespawnRoom, guest::read<uint8_t>(play, kPlayRoomNum));
  } else if ((guest::read<uint16_t>(down + kRespawnEntrance) & ~kEntranceLayerMask) !=
             entranceNow()) {
    return false;
  }
  guest::write<uint16_t>(place + kRespawnEntrance, entranceNow());
  guest::write<int16_t>(place + kRespawnPlayerParams, kRespawnPlayerParamsDown);
  // What the grotto Link is in holds.
  guest::write<uint8_t>(place + kRespawnData,
                        guest::read<uint8_t>(respawnPoint(kRespawnModeReturn) + kRespawnData));
  guest::write<uint32_t>(place + kRespawnTempSwitch,
                         guest::read<uint32_t>(play, kPlayTempSwitchFlags));
  for (uint32_t word = 0; word < 2; ++word) {
    guest::write<uint32_t>(
        place + kRespawnTempCollect + word * sizeof(uint32_t),
        guest::read<uint32_t>(play, kPlayTempCollectFlags + word * sizeof(uint32_t)));
  }
  return true;
}

// The next read of a file takes the one the app put in the buffer.
bool returning = false;
// The return point, which the start used: back to the grotto's own entrance once Link stands.
bool owesReturnPoint = false;

} // namespace

void updateKeptPlay(void *play, bool ready) {
  slotLink().kept_file = fileBuffer(play);
  if (owesReturnPoint && ready) {
    owesReturnPoint = false;
    copy(respawnPoint(kRespawnModeReturn),
         keptPlace() + __builtin_offsetof(KeptPlace, respawn) +
             kRespawnModeReturn * kRespawnDataSize,
         kRespawnDataSize);
  }
}

void keepPlay(void *play) {
  // A save on its way to the card is read from the buffer.
  if (!keepable(play) ||
      guest::read<int16_t>(play, kPlaySaveWriter + kSaveWriterState) != kSaveWriterIdle) {
    return;
  }
  const uintptr_t kept = keptPlace();
  if (!placeOf(play, kept + __builtin_offsetof(KeptPlace, place))) {
    return;
  }
  copy(kept + __builtin_offsetof(KeptPlace, respawn), kRespawns, kRespawnCount * kRespawnDataSize);
  guest::write<int32_t>(kept + __builtin_offsetof(KeptPlace, file),
                        guest::read<int16_t>(kCommonData + kCommonFileNum));
  guest::function<SaveAtStatueFn>(kPlaySaveAtStatue)(play, entranceNow());
  slotLink().kept_size = kSaveFileSize;
}

// SaveFile_Load's read of the card (hooks.s): true when it is not to be read.
bool takeKeptFile(const void *buffer) {
  if (!returning) {
    return false;
  }
  returning = false;
  copy(kCommonData, reinterpret_cast<uintptr_t>(buffer), kSaveFileSize);
  return true;
}

void returnToPlay(void *play) {
  const uintptr_t kept = keptPlace();
  returning = true;
  loadFile(play, guest::read<int32_t>(kept + __builtin_offsetof(KeptPlace, file)));
  const uintptr_t place = kept + __builtin_offsetof(KeptPlace, place);
  copy(kRespawns, kept + __builtin_offsetof(KeptPlace, respawn), kRespawnCount * kRespawnDataSize);
  copy(respawnPoint(kRespawnModeDown), place, kRespawnDataSize);
  copy(respawnPoint(kRespawnModeReturn), place, kRespawnDataSize);
  guest::write<uint32_t>(kCommonData + kCommonEntrance,
                         guest::read<uint16_t>(place + kRespawnEntrance));
  // A grotto's exit, which costs nothing where a void out's takes a heart.
  guest::write<int32_t>(kCommonData + kCommonRespawnFlag, kRespawnModeReturn + 1);
  owesReturnPoint = true;
}

} // namespace z3dmods::mm3d
