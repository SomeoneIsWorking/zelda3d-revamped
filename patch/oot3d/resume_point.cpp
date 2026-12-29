// Resume at the saved place: every save from play keeps Link's scene, room, place and facing in the
// file's unused bytes (SaveContext.unused_EA4), and loading that file starts him there through the
// game's own respawn, the one a grotto's exit takes. Off, or wherever the game's state would not match
// the place, the game's own restart rule (Sram_OpenSave) stands. RE: decomp/oot3d docs/save.md.
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {
namespace {

// The record, kept in the saved block's unused bytes; zero when none.
struct Record {
  uint8_t marker;
  uint8_t scene;
  uint8_t room;
  uint8_t check;
  int16_t entrance;
  // The file's save count as Sram_WriteSave leaves it: a file saved since without a record (the
  // option off, another build, the game itself) no longer matches.
  uint16_t saveCount;
  int16_t pos[3];
  int16_t yaw;
};
static_assert(sizeof(Record) == kSaveResumeRecordSize);
constexpr uint8_t kRecordMarker = 0xA7;

uint8_t checkOf(const Record &record) {
  const auto *bytes = reinterpret_cast<const uint8_t *>(&record);
  uint8_t sum = 0x5A;
  for (uint32_t i = 0; i < sizeof(Record); ++i) {
    if (i != __builtin_offsetof(Record, check)) {
      sum = static_cast<uint8_t>(sum + bytes[i]);
    }
  }
  return sum;
}

volatile uint8_t *recordBytes() {
  return reinterpret_cast<volatile uint8_t *>(kSaveContext + kSaveResumeRecord);
}

void store(const Record &record) {
  const auto *bytes = reinterpret_cast<const uint8_t *>(&record);
  for (uint32_t i = 0; i < sizeof(Record); ++i) {
    recordBytes()[i] = bytes[i];
  }
}

Record load() {
  Record record;
  auto *bytes = reinterpret_cast<uint8_t *>(&record);
  for (uint32_t i = 0; i < sizeof(Record); ++i) {
    bytes[i] = recordBytes()[i];
  }
  return record;
}

uintptr_t save(uint32_t offset) {
  return kSaveContext + offset;
}

uintptr_t respawnPoint(int32_t mode) {
  return save(kSaveRespawn) + mode * kRespawnDataSize;
}

// The scenes Link can be put back in. Not: the boss rooms and Ganon's tower, its collapse and
// the two fights, which Sram_OpenSave sends elsewhere (a fight's state is not saved), nor the
// fairy fountains and grottos, where Gameplay_SetupRespawnPoint sets no point (their exits go
// back by the return point, which the file does not keep). The dungeons themselves are
// fine: their room, switch and chest flags are saved with the file.
bool resumable(int32_t scene) {
  if (scene < 0) {
    return false;
  }
  if (scene >= kSceneBossFirst && scene <= kSceneBossLast) {
    return false;
  }
  switch (scene) {
  case kSceneGanonsTowerCollapse:
  case kSceneGanonsCastleCollapse:
  case kSceneGanondorfBoss:
  case kSceneGanonsTowerCollapseExterior:
  case kSceneGanonBoss:
  case kSceneFairysFountain:
  case kSceneGrottos:
    return false;
  default:
    return true;
  }
}

int16_t toUnits(float value) {
  return static_cast<int16_t>(value < 0 ? value - 0.5F : value + 0.5F);
}

// Where to put Link back for a save from this play state: where he stands on the scene's own
// floor, else the point a void out in this room returns him to; false where neither holds.
bool pointOf(void *play, Record &record) {
  const auto scene = guest::read<int16_t>(play, kPlaySceneNum);
  if (!resumable(scene) || guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0) {
    return false;
  }
  // A timer or a minigame under way is not in the file.
  if (guest::read<int16_t>(save(kSaveTimer1State)) != 0 || guest::read<int16_t>(save(kSaveTimer2State)) != 0 ||
      guest::read<int8_t>(play, kPlayShootingGallery) != 0 || guest::read<int8_t>(play, kPlayBombchuBowling) != 0) {
    return false;
  }
  const uintptr_t player = playerOf(play);
  if (player == 0) {
    return false;
  }
  const void *link = reinterpret_cast<const void *>(player);
  if ((guest::read<uint32_t>(link, kPlayerStateFlags1) & kPlayerState1Dead) != 0) {
    // Game over's save: the game's own restart.
    return false;
  }
  const auto entrance = guest::read<int32_t>(save(kSaveEntranceIndex));
  record.scene = static_cast<uint8_t>(scene);
  record.entrance = static_cast<int16_t>(entrance);
  const bool grounded = (guest::read<uint16_t>(link, kActorBgCheckFlags) & kBgCheckFlagGround) != 0 &&
                        guest::read<uint8_t>(link, kActorFloorBgId) == kBgCheckScene &&
                        guest::read<uint32_t>(link, kPlayerRideActor) == 0;
  if (grounded) {
    const int8_t room = guest::read<int8_t>(play, kPlayRoomCtx + kRoomCurNum);
    if (room < 0) {
      return false;
    }
    record.room = static_cast<uint8_t>(room);
    for (uint32_t axis = 0; axis < 3; ++axis) {
      record.pos[axis] = toUnits(guest::read<float>(link, kActorWorld + axis * sizeof(float)));
    }
    record.yaw = guest::read<int16_t>(link, kActorShape + kActorShapeRot + sizeof(int16_t));
    return true;
  }
  // In the air, in water, on a ledge, a ladder, a platform or a horse: the room's own point, set
  // by the game for this entrance.
  const auto *down = reinterpret_cast<const void *>(respawnPoint(kRespawnModeDown));
  if (guest::read<int16_t>(down, kRespawnEntrance) != static_cast<int16_t>(entrance)) {
    return false;
  }
  record.room = guest::read<uint8_t>(down, kRespawnRoom);
  for (uint32_t axis = 0; axis < 3; ++axis) {
    record.pos[axis] = toUnits(guest::read<float>(down, kRespawnPos + axis * sizeof(float)));
  }
  record.yaw = guest::read<int16_t>(down, kRespawnYaw);
  return true;
}

} // namespace

// Sram_WriteSave's entry (hooks.s save_entry), before it sums and copies the block.
void recordResumePoint(void *state, int32_t fileSelect) {
  if (options().resumeWhereSaved == 0 || fileSelect != 0) {
    // Off, the bytes are left as the game leaves them: a record from before no longer matches
    // the save count this write sets. File select's own write of a file it loaded keeps its record.
    return;
  }
  Record record = {};
  if (guest::read<uint8_t>(state, kGameStateType) == kGameStateTypePlay &&
      guest::read<int32_t>(save(kSaveFileNum)) != kFileNumDebug && pointOf(state, record)) {
    record.marker = kRecordMarker;
    // Sram_WriteSave adds one to the count after this, with fileSelect 0.
    record.saveCount = static_cast<uint16_t>(guest::read<uint16_t>(save(kSaveSaveCount)) + 1);
    record.check = checkOf(record);
  }
  store(record);
}

// FileSelect_LoadGame's return (hooks.s load_game_return): the file is in gSaveContext, its
// entrance set by the game's rule and the respawn cleared.
void applyResumePoint() {
  if (options().resumeWhereSaved == 0) {
    return;
  }
  const Record record = load();
  if (record.marker != kRecordMarker || record.check != checkOf(record) || record.saveCount == 0 ||
      record.saveCount != guest::read<uint16_t>(save(kSaveSaveCount)) ||
      record.scene != guest::read<uint16_t>(save(kSaveSceneIndex)) || !resumable(record.scene) ||
      record.entrance < 0) {
    return;
  }
  // The entrance of the scene, then the point with its room, place and facing, which Player_Init
  // stands Link on: a grotto's exit (the return point), which costs nothing where a void out's
  // takes a heart. Player_Init sets no down point after that exit, so the down point, where a
  // void out in this room returns him, is the same place.
  guest::write<int32_t>(reinterpret_cast<void *>(save(kSaveEntranceIndex)), 0, record.entrance);
  constexpr int32_t kModes[] = {kRespawnModeDown, kRespawnModeReturn};
  for (const int32_t mode : kModes) {
    auto *point = reinterpret_cast<void *>(respawnPoint(mode));
    for (uint32_t axis = 0; axis < 3; ++axis) {
      guest::write<float>(point, kRespawnPos + axis * sizeof(float), static_cast<float>(record.pos[axis]));
    }
    guest::write<int16_t>(point, kRespawnYaw, record.yaw);
    guest::write<int16_t>(point, kRespawnPlayerParams, kRespawnPlayerParamsDown);
    guest::write<int16_t>(point, kRespawnEntrance, record.entrance);
    guest::write<uint8_t>(point, kRespawnRoom, record.room);
    guest::write<uint8_t>(point, kRespawnData, 0);
    guest::write<uint32_t>(point, kRespawnTempSwch, 0);
    guest::write<uint32_t>(point, kRespawnTempCollect, 0);
  }
  guest::write<int32_t>(reinterpret_cast<void *>(save(kSaveRespawnFlag)), 0, kRespawnFlagReturn);
}

} // namespace z3dmods::oot3d
