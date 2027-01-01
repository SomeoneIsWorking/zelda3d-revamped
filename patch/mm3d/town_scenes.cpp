#include "town_scenes.hpp"

#include "../common/guest.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "town_light.hpp"
#include "town_objects.hpp"
#include "town_parts.hpp"
#include "town_passages.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using AllocFn = void *(*)(uintptr_t heap, uint32_t size, uintptr_t tag);
using FreeFn = void (*)(uintptr_t heap, void *memory);
using JobNewFn = void *(*)(const char *path);
using JobSubmitFn = void (*)(uintptr_t jobs, void *job);
using JobFn = void (*)(void *job);
using CommandFn = int32_t (*)(uint8_t *file, void *play, uint8_t *command);
using ArchiveInitFn = void (*)(void *archive, int32_t id, void *file, uint32_t size, uint32_t kind);
using ArchiveFn = void (*)(void *archive);
using PlayFn = void (*)(void *play);
using PlayRoomFn = void (*)(void *play, void *room);
using SceneNumFn = int32_t (*)(int32_t scene);

// The game names its allocations; ours has no name.
constexpr uintptr_t kUntagged = 0;
// Of a play state, as much as the making of a scene's ground takes: to the end of the ground.
constexpr uint32_t kStageSize = kPlayCollision + kCollisionSize;
// What a ground of the town takes of the arena: 0x40000 at most, and the lists of moving ground.
constexpr uint32_t kGroundMemory = 0x48000;
constexpr uint32_t kArenaMask = ~0xFU;
// A room number no section has, for those who stay behind.
constexpr int8_t kLeftBehind = 1;
constexpr int8_t kNoRoom = -1;
constexpr int8_t kTownRoom = 0; // each section's only one

// A section's scene while it is not the one in play.
struct Scene {
  uint8_t *info;
  uint8_t *archiveFile;
  uint8_t *stage; // holds its ground
  void *ground;   // the memory of its ground; the play state's own for the scene it began with
  uint32_t archive[kArchiveSize / sizeof(uint32_t)];
};

struct Town {
  Scene scenes[town::kSectionCount];
  bool ready;
  bool making; // a ground, by the same call that asks for it
};

Town townNow;

void *allocate(uint32_t size) {
  return guest::function<AllocFn>(kHeapAlloc)(kGameHeap, size, kUntagged);
}

void release(void *memory) {
  if (memory != nullptr) {
    guest::function<FreeFn>(kHeapFree)(kGameHeap, memory);
  }
}

uint32_t sectionOf(uint16_t entrance) {
  return (entrance >> kEntranceSceneShift) - kEntranceSceneTownFirst;
}

uint16_t entranceOfSection(uint32_t section) {
  return static_cast<uint16_t>((kEntranceSceneTownFirst + section) << kEntranceSceneShift);
}

uintptr_t pathOf(uint32_t scene) {
  return kSceneTable + scene * kSceneTableEntrySize + kSceneTableInfoPath;
}

void *read(uintptr_t path) {
  void *const job = guest::function<JobNewFn>(kFileJobCreate)(reinterpret_cast<const char *>(path));
  guest::function<JobSubmitFn>(kFileJobSubmit)(kFileJobs, job);
  return job;
}

// The file of a job, waited for; nullptr for none.
uint8_t *receive(void *job, uint32_t &size) {
  guest::function<JobFn>(kFileJobWait)(job);
  const bool there = guest::read<int32_t>(job, kFileJobResult) >= 0;
  auto *const file = there ? guest::read<uint8_t *>(job, kFileJobData) : nullptr;
  size = guest::read<uint32_t>(job, kFileJobSize);
  guest::function<JobFn>(kFileJobDelete)(job);
  return file;
}

void run(uint8_t *file, void *play, uint8_t *command) {
  const auto handler =
      guest::read<CommandFn>(kSceneCommandHandlers + command[0] * sizeof(uintptr_t));
  handler(file + kRoomBase, play, command);
}

// Runs those of a file's commands that `wanted` has a bit for.
void runCommands(uint8_t *file, void *play, uint32_t wanted) {
  for (uint8_t *command = file + kRoomBase; command[0] != kRoomCommandEnd;
       command += kRoomCommandSize) {
    if (command[0] < 32 && (wanted >> command[0] & 1U) != 0) {
      run(file, play, command);
    }
  }
}

template <typename... Ids> constexpr uint32_t commands(Ids... ids) {
  return ((1U << ids) | ...);
}

// Left out of a scene's: Link and the objects of the start (00), the ground (03), the kept object
// (07), the sky and the clock (10, 11, 12), which the town has in common, and other layers (18).
constexpr uint32_t kSceneCommands = commands(0x02, 0x04, 0x05, 0x06, 0x0C, 0x0D, 0x0E, 0x0F, 0x13,
                                             0x15, 0x17, 0x19, 0x1A, 0x1B, 0x1C, 0x1E, 0x1F);
// Left out of a room's: its model (0A), which it has already.
constexpr uint32_t kRoomCommands = commands(0x01, 0x08, 0x0B, 0x16);

// The ground of a scene not in play, made by the game's own command in a stand-in play state.
bool makeGround(Scene &scene, uint32_t number) {
  scene.ground = allocate(kGroundMemory);
  uint8_t *const command = commandOf(scene.info, kSceneCommandCollision);
  if (scene.ground == nullptr || command == nullptr) {
    return false;
  }
  guest::write<int16_t>(scene.stage, kPlaySceneNum, static_cast<int16_t>(number));
  guest::write<uintptr_t>(scene.stage, kPlayArenaTail,
                          (reinterpret_cast<uintptr_t>(scene.ground) + kGroundMemory) & kArenaMask);
  townNow.making = true;
  run(scene.info, scene.stage, command);
  townNow.making = false;
  return true;
}

bool makeStages() {
  for (Scene &scene : townNow.scenes) {
    scene.stage = static_cast<uint8_t *>(allocate(kStageSize));
    if (scene.stage == nullptr) {
      return false;
    }
    for (uint32_t at = 0; at < kStageSize; at += sizeof(uint32_t)) {
      guest::write<uint32_t>(scene.stage, at, 0);
    }
  }
  return true;
}

// People of two sections want the object of the fields, which each room's own list leaves out.
void keepFieldObject(void *play) {
  auto *const info = guest::read<uint8_t *>(play, kPlaySceneFile);
  const uint8_t *const own = commandOf(info, kSceneCommandKeep);
  if (own != nullptr && guest::read<uint32_t>(own, 4) != 0) {
    return;
  }
  uint32_t command[2] = {kSceneCommandKeep, kObjectFieldKeep};
  run(info, play, reinterpret_cast<uint8_t *>(command));
}

Scene &sceneIn(uint16_t entrance) {
  return townNow.scenes[sectionOf(entrance)];
}

// An id of the people a room's file lists.
bool lists(uint8_t *file, int16_t id) {
  const uint8_t *const command = commandOf(file, kSceneCommandActors);
  if (command == nullptr) {
    return false;
  }
  const auto offset = guest::read<uint32_t>(command, 4);
  const uint8_t *const entries = offset >= reinterpret_cast<uintptr_t>(file)
                                     ? reinterpret_cast<const uint8_t *>(offset)
                                     : file + kRoomBase + offset;
  for (uint32_t i = 0; i < command[1]; ++i) {
    if ((guest::read<uint16_t>(entries, i * kActorEntrySize) & kActorEntryIdMask) == id) {
      return true;
    }
  }
  return false;
}

void readFlags(void *play, uint32_t scene) {
  uint8_t *const actors = static_cast<uint8_t *>(play) + kPlayActorCtx;
  const int32_t index =
      guest::function<SceneNumFn>(kPlayGetOriginalSceneNum)(static_cast<int32_t>(scene));
  const uintptr_t kept = kCommonData + kCommonSceneFlags + index * kSceneFlagsSize;
  const auto word = [kept](uint32_t at) {
    return guest::read<uint32_t>(kept + at * sizeof(uint32_t));
  };
  guest::write(actors, kActorCtxChests, word(0));
  guest::write(actors, kActorCtxSwitches, word(1));
  guest::write(actors, kActorCtxSwitches + 4, word(2));
  guest::write<uint32_t>(actors, kActorCtxSwitches + 8, 0);
  guest::write<uint32_t>(actors, kActorCtxSwitches + 12, 0);
  guest::write(actors, kActorCtxCleared, word(3));
  guest::write<uint32_t>(actors, kActorCtxClearedTemp, 0);
  guest::write(actors, kActorCtxCollected, word(4));
  for (uint32_t i = 1; i < 4; ++i) {
    guest::write<uint32_t>(actors, kActorCtxCollected + i * sizeof(uint32_t), 0);
  }
}

} // namespace

uint32_t sceneOf(uint16_t entrance) {
  const uintptr_t spawns = guest::read<uintptr_t>(
      kSceneEntranceTable + (entrance >> kEntranceSceneShift) * kSceneEntranceTableEntrySize +
      kSceneEntranceSpawns);
  const int32_t scene = guest::read<int8_t>(guest::read<uintptr_t>(spawns));
  return static_cast<uint32_t>(scene < 0 ? -scene : scene);
}

void prepareTownScenes(void *play) {
  const auto here = guest::read<uint16_t>(kCommonData + kCommonEntrance);
  if (townNow.making || townNow.ready || options().walkThroughTown == 0 || !town::in(here) ||
      (here & kEntranceLayerMask) != 0 ||
      guest::read<int32_t>(kCommonData + kCommonSceneLayer) != 0) {
    return;
  }
  void *infos[town::kSectionCount];
  void *archives[town::kSectionCount];
  for (uint32_t i = 0; i < town::kSectionCount; ++i) {
    if (i != sectionOf(here)) {
      const uint32_t scene = sceneOf(entranceOfSection(i));
      infos[i] = read(pathOf(scene));
      archives[i] = read(pathOf(scene) + kSceneTableArchivePath - kSceneTableInfoPath);
    }
  }
  bool ready = makeStages();
  for (uint32_t i = 0; i < town::kSectionCount; ++i) {
    if (i == sectionOf(here)) {
      continue;
    }
    Scene &scene = townNow.scenes[i];
    uint32_t size = 0;
    scene.info = receive(infos[i], size);
    scene.archiveFile = receive(archives[i], size);
    if (scene.archiveFile != nullptr) {
      guest::function<ArchiveInitFn>(kArchiveInit)(scene.archive, kNoRoom, scene.archiveFile, size,
                                                   0);
    }
    ready = ready && scene.info != nullptr && scene.archiveFile != nullptr &&
            makeGround(scene, sceneOf(entranceOfSection(i)));
  }
  keepFieldObject(play);
  townNow.ready = ready;
}

void freeTownScenes() {
  for (Scene &scene : townNow.scenes) {
    if (scene.archiveFile != nullptr) {
      guest::function<ArchiveFn>(kArchiveDestroy)(scene.archive);
    }
    release(scene.archiveFile);
    release(scene.info);
    release(scene.ground);
    release(scene.stage);
    scene.archiveFile = nullptr;
    scene.info = nullptr;
    scene.ground = nullptr;
    scene.stage = nullptr;
  }
  townNow.ready = false;
}

bool townScenesReady() {
  return townNow.ready;
}

namespace {

// As the game does before a scene's commands: the Laundry Pool has no cutscenes, North no doors.
void emptyLists(void *play) {
  guest::write<uint8_t>(play, kPlayDoorCount, 0);
  guest::function<PlayRoomFn>(kCutsceneInitContext)(play,
                                                    static_cast<uint8_t *>(play) + kPlayCutscene);
  guest::write<uint32_t>(play, kPlayPaths, 0);
}

// Where the entrance puts Link, which people ask of the play state later. Command 0x00, which sets
// it, would bring in his object again.
void setSpawn(void *play, uint16_t entrance) {
  const auto spawns = guest::read<uintptr_t>(
      kSceneEntranceTable + (entrance >> kEntranceSceneShift) * kSceneEntranceTableEntrySize +
      kSceneEntranceSpawns);
  const auto at = guest::read<uintptr_t>(
      spawns + (entrance >> kEntranceSpawnShift & kEntranceSpawnMask) * sizeof(uintptr_t));
  const auto spawn = guest::read<uint8_t>(at + 1);
  guest::write(play, kPlaySpawn, spawn);
  auto *const file = guest::read<uint8_t *>(play, kPlaySceneFile);
  const uint8_t *const command = commandOf(file, 0x00);
  auto list = guest::read<uintptr_t>(command, 4);
  if ((guest::read<uint16_t>(command, 2) & 1U) == 0) { // not made an address yet
    list += reinterpret_cast<uintptr_t>(file) + kRoomBase;
  }
  const auto entries = guest::read<const uint8_t *>(play, kPlayEntrances);
  guest::write(play, kPlayLinkEntry, list + entries[spawn * 2] * kActorEntrySize);
}

// The files of a section in the play state's place, and what was there in its own.
void swapFiles(void *play, Scene &scene) {
  uint8_t *const in = static_cast<uint8_t *>(play);
  const auto info = guest::read<uint8_t *>(play, kPlaySceneFile);
  const auto archiveFile = guest::read<uint8_t *>(play, kPlaySceneArchiveFile);
  guest::write(play, kPlaySceneFile, scene.info);
  guest::write(play, kPlaySceneArchiveFile, scene.archiveFile);
  scene.info = info;
  scene.archiveFile = archiveFile;
  swapWords(in + kPlaySceneArchive, scene.archive, kArchiveSize);
}

} // namespace

void animateTownRoom(void *play, void *room, uint16_t entrance) {
  if (!townNow.ready) {
    return;
  }
  Scene &scene = sceneIn(entrance);
  swapFiles(play, scene);
  // The files' names go by the room's number, which a room not in play has not.
  const auto number = guest::read<int8_t>(room, 0);
  guest::write<int8_t>(room, 0, kTownRoom);
  guest::function<PlayRoomFn>(kRoomInitAnims)(play, room);
  guest::write(room, 0, number);
  swapFiles(play, scene);
}

namespace {

// Whether an actor goes over with Link: what he holds, and who has no room and is not one of his
// section's own people.
bool followsLink(const void *play, const void *actor) {
  const void *const player = playerOf(play);
  if (actor == player || actor == guest::read<const void *>(player, kPlayerHeldActor)) {
    return true;
  }
  auto *const room =
      guest::read<uint8_t *>(static_cast<const uint8_t *>(play) + kPlayRoomNum, kRoomFile);
  return guest::read<int8_t>(actor, kActorRoom) < 0 &&
         !lists(room, guest::read<int16_t>(actor, kActorId));
}

} // namespace

void leaveTownPeople(void *play) {
  eachActor(play, [play](uint8_t *actor) {
    guest::write<int8_t>(actor, kActorRoom, followsLink(play, actor) ? kNoRoom : kLeftBehind);
  });
  guest::function<PlayRoomFn>(kActorRemoveOutsideRooms)(play, static_cast<uint8_t *>(play) +
                                                                  kPlayActorCtx);
  // Kafei and who turns night into day went with them, and the next section has its own.
  for (uint32_t i = 0; i < kPlayOnlyOnesSize; i += sizeof(uint32_t)) {
    guest::write<uint32_t>(play, kPlayOnlyOnes + i, 0);
  }
  guest::write<uint8_t>(play, kPlayOtherIsThere, 0);
  guest::write<uint32_t>(play, kPlayCountedOnes, kPlayCountedOnesStart);
  guest::write<uint32_t>(play, kPlayCountedOthers, kPlayCountedOthersStart);
}

void enterTownScene(void *play, uint16_t entrance) {
  const auto from = guest::read<uint16_t>(kCommonData + kCommonEntrance);
  uint8_t *const in = static_cast<uint8_t *>(play);
  guest::function<PlayFn>(kPlaySaveSceneFlags)(play);

  // The scene left keeps its files and ground in its own place, the one entered gives them up.
  Scene &left = sceneIn(from);
  Scene &entered = sceneIn(entrance);
  swapWords(in + kPlayCollision, left.stage + kPlayCollision, kCollisionSize);
  swapWords(in + kPlayCollision, entered.stage + kPlayCollision, kCollisionSize);
  swapFiles(play, entered);
  swapWords(&left.archive, &entered.archive, kArchiveSize);
  left.info = entered.info;
  left.archiveFile = entered.archiveFile;
  entered.info = nullptr;
  entered.archiveFile = nullptr;

  const uint32_t scene = sceneOf(entrance);
  guest::write<uint32_t>(kCommonData + kCommonEntrance, entrance);
  guest::write<int16_t>(play, kPlaySceneNum, static_cast<int16_t>(scene));
  guest::write<uintptr_t>(play, kPlayScenePaths, pathOf(scene));
  readFlags(play, scene);

  const auto starting = guest::read<int32_t>(play, kPlayStarting);
  guest::write(play, kPlayStarting, starting + 1);
  emptyLists(play);
  // The command that loads a map frees none, and play's end is far off.
  guest::function<void (*)()>(kMinimapDestroy)();
  leaveTownLight(play);
  runCommands(guest::read<uint8_t *>(play, kPlaySceneFile), play, kSceneCommands);
  enterTownLight(play);
  guest::write(play, kPlayStarting, starting);
  setSpawn(play, entrance);

  auto *const room = guest::read<uint8_t *>(in + kPlayRoomNum, kRoomFile);
  keepTownObjects(play, room);
  runCommands(room, play, kRoomCommands);
  giveTownObjects(play);
  guest::function<PlayFn>(kSetSceneRestrictions)(play);
}

} // namespace z3dmods::mm3d
