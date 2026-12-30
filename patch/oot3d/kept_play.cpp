// The play under way kept over a boot of the game, for an option the game reads as it boots
// (app/src/kept_play.hpp): the file as a save now would write it, never on the card, with where
// Link stands and what of the play the file does not hold. The title of the next boot loads that
// through file select's own load of a file, and starts it there. RE: decomp/oot3d docs/save.md.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "resume_point.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {
namespace {

// What the file does not hold, in the link block's kept_place.
struct KeptPlace {
  ResumeRecord place;
  // The scene's temporary flags: what was opened and moved since Link came in.
  uint32_t tempSwch;
  uint32_t tempCollect;
  int32_t file;
  // A load gives a file at least three hearts.
  int16_t health;
  uint8_t masterQuest;
  uint8_t respawn[kRespawnModes * kRespawnDataSize];
};
static_assert(sizeof(KeptPlace) <= sizeof(SlotLink::kept_place));

// The file's bytes went into the first slot's copy, which file select reads again as it opens.
constexpr uintptr_t kKeptFile = kSaveSlotFiles;

void copy(uintptr_t to, uintptr_t from, uint32_t size) {
  for (uint32_t at = 0; at < size; ++at) {
    guest::write<uint8_t>(to + at, guest::read<uint8_t>(from + at));
  }
}

uintptr_t keptPlace() {
  return reinterpret_cast<uintptr_t>(slotLink().kept_place);
}

uintptr_t respawnPoint(int32_t mode) {
  return kSaveContext + kSaveRespawn + mode * kRespawnDataSize;
}

// The return point, which the start used: back to the grotto's own entrance once Link stands.
bool owesReturnPoint = false;

} // namespace

void updateKeptPlay(void *, bool ready) {
  slotLink().kept_file = kKeptFile;
  if (owesReturnPoint && ready) {
    owesReturnPoint = false;
    copy(respawnPoint(kRespawnModeReturn),
         keptPlace() + __builtin_offsetof(KeptPlace, respawn) +
             kRespawnModeReturn * kRespawnDataSize,
         kRespawnDataSize);
  }
}

void keepPlay(void *play) {
  KeptPlace kept;
  kept.tempSwch = 0;
  kept.tempCollect = 0;
  kept.file = guest::read<int32_t>(kSaveContext + kSaveFileNum);
  if (kept.file < 0 || kept.file >= kSaveSlots || saveWriting() ||
      !placeOf(play, kept.place, true)) {
    return;
  }
  kept.health = guest::read<int16_t>(kSaveContext + kSaveHealth);
  kept.masterQuest = guest::read<uint8_t>(kQuest) == kQuestMasterByte0 &&
                     guest::read<uint8_t>(kQuest + 31) == kQuestMasterByte31;
  copy(reinterpret_cast<uintptr_t>(kept.respawn), respawnPoint(0), sizeof(kept.respawn));
  // The game's own reading of the flags, into a point this boot has no more use for.
  guest::function<void (*)(void *, int32_t, int32_t)>(kGameplaySetupRespawnPoint)(
      play, kRespawnModeReturn, kRespawnPlayerParamsDown);
  const uintptr_t point = respawnPoint(kRespawnModeReturn);
  if (guest::read<int16_t>(point + kRespawnEntrance) == kept.place.entrance) {
    kept.tempSwch = guest::read<uint32_t>(point + kRespawnTempSwch);
    kept.tempCollect = guest::read<uint32_t>(point + kRespawnTempCollect);
  }
  copy(keptPlace(), reinterpret_cast<uintptr_t>(&kept), sizeof(kept));

  // As Sram_WriteSave makes the file, but for its count and its date.
  beforeSave();
  guest::write<int16_t>(kSaveContext + kSaveSceneIndex, guest::read<int16_t>(play, kPlaySceneNum));
  guest::function<void (*)(void *)>(kPlaySaveSceneFlags)(play);
  guest::write<uint16_t>(kSaveContext + kSaveFileChecksum, 0);
  guest::write<uint16_t>(kSaveContext + kSaveFileChecksum,
                         guest::function<uint16_t (*)(uintptr_t, uint32_t, int32_t)>(kSaveChecksum)(
                             kSaveContext, kSaveFileSize, 0));
  copy(kKeptFile, kSaveContext, kSaveFileSize);
  slotLink().kept_size = kSaveFileSize;
}

void returnToPlay(void *play) {
  KeptPlace kept;
  copy(reinterpret_cast<uintptr_t>(&kept), keptPlace(), sizeof(kept));
  if (kept.file < 0 || kept.file >= kSaveSlots) {
    return;
  }
  if (kept.masterQuest != 0) {
    guest::write<uint8_t>(kQuest, kQuestMasterByte0);
    guest::write<uint8_t>(kQuest + 31, kQuestMasterByte31);
  }
  const int32_t slot = kept.file + (kept.masterQuest != 0 ? kSaveSlots : 0);
  if (slot != 0) {
    copy(kSaveSlotFiles + slot * kSaveSlotSize, kKeptFile, kSaveFileSize);
  }
  guest::write<int32_t>(kSaveSlotsUsed + slot * sizeof(int32_t), 1);
  startSlot(play, kept.file);

  guest::write<int16_t>(kSaveContext + kSaveHealth, kept.health);
  startAt(kept.place);
  const auto *points = reinterpret_cast<const uint8_t *>(kept.respawn);
  constexpr int32_t kModes[] = {kRespawnModeDown, kRespawnModeReturn};
  for (const int32_t mode : kModes) {
    const uintptr_t point = respawnPoint(mode);
    guest::write<uint32_t>(point + kRespawnTempSwch, kept.tempSwch);
    guest::write<uint32_t>(point + kRespawnTempCollect, kept.tempCollect);
    // What the grotto Link is in holds.
    guest::write<uint8_t>(point + kRespawnData,
                          points[kRespawnModeReturn * kRespawnDataSize + kRespawnData]);
  }
  for (int32_t mode = kRespawnModeReturn + 1; mode < kRespawnModes; ++mode) {
    copy(respawnPoint(mode), reinterpret_cast<uintptr_t>(points) + mode * kRespawnDataSize,
         kRespawnDataSize);
  }
  owesReturnPoint = true;
}

} // namespace z3dmods::oot3d
