#include "town_objects.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"
#include "town_parts.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using FreeFn = void (*)(uintptr_t heap, void *memory);
using JobNewFn = void *(*)(const char *path);
using JobSubmitFn = void (*)(uintptr_t jobs, void *job);
using ArchiveInitFn = void (*)(void *archive, int32_t id, void *file, uint32_t size, uint32_t kind);
using ArchiveFn = void (*)(void *archive);
using JobFn = void (*)(void *job);

// More than a room lists.
constexpr uint32_t kMost = 32;
// Asked for and not in yet; the game's own reads find a place beside them.
constexpr uint32_t kAtOnce = 2;

struct Wanted {
  int16_t id;
  void *job; // from when it is asked for until it is in
  bool in;
  void *file; // nullptr for an object without one
  uint32_t size;
  uint32_t archive[kArchiveSize / sizeof(uint32_t)]; // set up once `file` is in
};

struct Ahead {
  Wanted objects[kMost];
  uint32_t count;
};

Ahead ahead;

bool isIn(const void *job) {
  return job != nullptr && guest::read<int8_t>(job, kFileJobDone) != 0;
}

uint8_t *objectSlot(void *play, uint32_t slot) {
  return static_cast<uint8_t *>(play) + kPlayObjectCtx + kObjectSlots + slot * kObjectEntrySize;
}

void swapObjects(void *play, uint32_t one, uint32_t other) {
  if (one == other) {
    return;
  }
  swapWords(objectSlot(play, one), objectSlot(play, other), kObjectEntrySize);
  eachActor(play, [one, other](uint8_t *actor) {
    const auto slot = guest::read<int8_t>(actor, kActorObjectSlot);
    if (slot == static_cast<int8_t>(one) || slot == static_cast<int8_t>(other)) {
      guest::write(actor, kActorObjectSlot, static_cast<int8_t>(slot == static_cast<int8_t>(one) ? other : one));
    }
  });
}

uint32_t timesInPlay(const void *play, int16_t id) {
  auto *const in = const_cast<void *>(play);
  const uint32_t count = guest::read<uint8_t>(play, kPlayObjectCtx + kObjectCount);
  uint32_t times = 0;
  for (uint32_t slot = 0; slot < count; ++slot) {
    times += guest::read<int16_t>(objectSlot(in, slot), kObjectEntryId) == id ? 1 : 0;
  }
  return times;
}

// How often the first `end` of a list name an object: some rooms list one twice.
uint32_t timesIn(const uint8_t *ids, uint32_t end, int16_t id) {
  uint32_t times = 0;
  for (uint32_t i = 0; i < end; ++i) {
    times += guest::read<int16_t>(ids, i * sizeof(int16_t)) == id ? 1 : 0;
  }
  return times;
}

// Takes a file that is in out of its job and sets it up as Object_UpdateEntries does.
void setUp(Wanted &object) {
  if (guest::read<int32_t>(object.job, kFileJobResult) >= 0) {
    object.file = guest::read<void *>(object.job, kFileJobData);
    object.size = guest::read<uint32_t>(object.job, kFileJobSize);
    guest::function<ArchiveInitFn>(kArchiveInit)(object.archive, object.id, object.file,
                                                 object.size, 0);
  }
  guest::function<JobFn>(kFileJobDelete)(object.job);
  object.job = nullptr;
  object.in = true;
}

} // namespace

void askTownObjects(const void *play, uint8_t *roomFile) {
  dropTownObjects();
  const uint8_t *const command = commandOf(roomFile, kSceneCommandObjects);
  if (command == nullptr) {
    return;
  }
  const uint8_t *const ids = roomFile + kRoomBase + guest::read<uint32_t>(command, 4);
  for (uint32_t i = 0; i < command[1] && ahead.count < kMost; ++i) {
    const auto id = guest::read<int16_t>(ids, i * sizeof(int16_t));
    if (timesIn(ids, i, id) >= timesInPlay(play, id)) {
      Wanted &object = ahead.objects[ahead.count];
      object.id = id;
      object.job = nullptr;
      object.in = false;
      object.file = nullptr;
      object.size = 0;
      ++ahead.count;
    }
  }
}

void readTownObjects() {
  uint32_t coming = 0;
  for (uint32_t i = 0; i < ahead.count && coming < kAtOnce; ++i) {
    Wanted &object = ahead.objects[i];
    if (object.in) {
      continue;
    }
    if (object.job == nullptr) {
      object.job = guest::function<JobNewFn>(kFileJobCreate)(
          reinterpret_cast<const char *>(kObjectTable + object.id * kObjectPathSize));
      guest::write<uint32_t>(object.job, kFileJobKey, kFileJobKeyObject | object.id);
      guest::function<JobSubmitFn>(kFileJobSubmit)(kFileJobs, object.job);
    } else if (isIn(object.job)) {
      setUp(object);
      // One an update: its textures are made here.
      return;
    }
    ++coming;
  }
}

bool townObjectsRead() {
  for (uint32_t i = 0; i < ahead.count; ++i) {
    if (!ahead.objects[i].in) {
      return false;
    }
  }
  return true;
}

void dropTownObjects() {
  for (uint32_t i = 0; i < ahead.count; ++i) {
    Wanted &object = ahead.objects[i];
    if (object.job != nullptr) {
      // The reading thread still holds it until it is in.
      guest::function<JobFn>(kFileJobWait)(object.job);
      setUp(object);
    }
    if (object.file != nullptr) {
      guest::function<ArchiveFn>(kArchiveDestroy)(object.archive);
      guest::function<FreeFn>(kHeapFree)(kGameHeap, object.file);
      object.file = nullptr;
    }
  }
  ahead.count = 0;
}

// The game loads all of a room's objects after the first that differs from the last room's. What is
// there already comes first here, in the slots as in the room's list, whose order means nothing.
void keepTownObjects(void *play, uint8_t *roomFile) {
  const uint8_t *const command = commandOf(roomFile, kSceneCommandObjects);
  if (command == nullptr) {
    return;
  }
  auto *const wanted =
      reinterpret_cast<int16_t *>(roomFile + kRoomBase + guest::read<uint32_t>(command, 4));
  const uint8_t *const objects = static_cast<const uint8_t *>(play) + kPlayObjectCtx;
  const uint32_t first = objects[kObjectCtxPersistent];
  const uint32_t count = objects[kObjectCount];
  uint32_t kept = 0;
  for (uint32_t i = 0; i < command[1]; ++i) {
    const int16_t id = wanted[i];
    for (uint32_t slot = first + kept; slot < count; ++slot) {
      if (guest::read<int16_t>(objectSlot(play, slot), kObjectEntryId) == id) {
        swapObjects(play, first + kept, slot);
        wanted[i] = wanted[kept];
        wanted[kept] = id;
        ++kept;
        break;
      }
    }
  }
}

// A slot that waits for its object takes the one set up, as the game leaves it once loaded.
void giveTownObjects(void *play) {
  const uint32_t count = guest::read<uint8_t>(play, kPlayObjectCtx + kObjectCount);
  for (uint32_t i = 0; i < ahead.count; ++i) {
    Wanted &object = ahead.objects[i];
    for (uint32_t slot = 0; slot < count && object.in; ++slot) {
      uint8_t *const entry = objectSlot(play, slot);
      if (guest::read<int16_t>(entry, kObjectEntryId) == -object.id &&
          guest::read<void *>(entry, kObjectEntryJob) == nullptr) {
        guest::write(entry, kObjectEntryId, object.id);
        object.in = false;
        if (object.file == nullptr) {
          continue;
        }
        guest::write(entry, kObjectEntryData, object.file);
        guest::write(entry, kObjectEntryFileSize, object.size);
        auto *const archive = reinterpret_cast<uint32_t *>(entry + kObjectEntryArchive);
        for (uint32_t word = 0; word < kArchiveSize / sizeof(uint32_t); ++word) {
          archive[word] = object.archive[word];
        }
        object.file = nullptr;
      }
    }
  }
  dropTownObjects();
}

} // namespace z3dmods::mm3d
