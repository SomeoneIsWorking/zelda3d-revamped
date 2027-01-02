#include "town_rooms.hpp"

#include "../common/guest.hpp"
#include "model_cut.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "town_objects.hpp"
#include "town_passages.hpp"
#include "town_scenes.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Play_Destroy, from hooks.s.
void destroyPlayGame(void *play);

namespace {

using AllocFn = void *(*)(uintptr_t heap, uint32_t size, uintptr_t tag);
using JobNewFn = void *(*)(const char *path);
using JobFn = void (*)(void *job);
using JobSubmitFn = void (*)(uintptr_t jobs, void *job);
using ModelNewFn = void *(*)(void *memory);
using ModelSetFn = void (*)(void *model, void *cmb);
using SceneFn = void *(*)();
using SceneAddFn = void *(*)(void *scene, void *model, uint32_t unused);
using RoomFn = void (*)(void *play, void *room);

// The job's room in its key, past any scene's, so that no room of the game's has the same.
constexpr uint32_t kJobRoom = 0xFE00000;
// A room's place from here on is the room's own; what is before says which it is and how it
// behaves.
constexpr uint32_t kRoomOwn = kRoomMesh;
// The game names its allocations; ours has no name.
constexpr uintptr_t kUntagged = 0;
// The section shown counts as this share of its distance squared, so that it does not change back
// and forth between two ways as near.
constexpr float kKept = 0.7F;
constexpr uint32_t kPathSize = 0x34;
constexpr char kSceneEnd[] = "_info.zsi";

// The section whose room stands in the play state's second room, or comes in for it.
struct NextRoom {
  uint16_t entrance; // one into it; 0 for none
  void *job;
};

NextRoom next;

// What is taken out of the room in play while the next section is beside it, and out of the next.
Cuts standIn;
Cuts reaching;

// The room gone through last, which a scene of one room leaves empty: the game draws and lights it
// beside the room in play and frees it with the scene.
uint8_t *secondRoom(void *play) {
  return static_cast<uint8_t *>(play) + kPlayPrevRoom;
}

uint8_t *firstRoom(void *play) {
  return static_cast<uint8_t *>(play) + kPlayRoomNum;
}

void dropJob() {
  if (next.job != nullptr) {
    guest::function<JobFn>(kFileJobDelete)(next.job);
    next.job = nullptr;
  }
}

// The scene's file's path with the first room's number in it; false for a name of another kind.
bool roomPath(uint32_t scene, char (&path)[kPathSize]) {
  const auto *const info = reinterpret_cast<const char *>(
      kSceneTable + scene * kSceneTableEntrySize + kSceneTableInfoPath);
  uint32_t length = 0;
  while (length < kPathSize && info[length] != '\0') {
    ++length;
  }
  constexpr uint32_t kEnd = sizeof(kSceneEnd) - 1;
  if (length < kEnd || length + 3 > kPathSize) {
    return false;
  }
  const uint32_t stem = length - kEnd;
  for (uint32_t i = 0; i < kEnd; ++i) {
    if (info[stem + i] != kSceneEnd[i]) {
      return false;
    }
  }
  for (uint32_t i = 0; i < stem; ++i) {
    path[i] = info[i];
  }
  path[stem] = '_';
  path[stem + 1] = '0';
  for (uint32_t i = 0; i <= kEnd; ++i) {
    path[stem + 2 + i] = kSceneEnd[i];
  }
  return true;
}

void ask(uint16_t entrance) {
  next.entrance = entrance;
  // Written to its end by roomPath.
  char path[kPathSize];
  const uint32_t scene = sceneOf(entrance);
  if (!roomPath(scene, path)) {
    return;
  }
  void *const job = guest::function<JobNewFn>(kFileJobCreate)(path);
  guest::write<uint32_t>(job, kFileJobKey, kFileJobKeyRoom | kJobRoom | scene);
  next.job = job;
  guest::function<JobSubmitFn>(kFileJobSubmit)(kFileJobs, job);
}

// A room file's model, and where its mesh entry puts it.
struct RoomModel {
  uint8_t *cmb; // nullptr for none
  const uint8_t *mesh;
  float place[3];
};

// What an offset in a room file stands for: the game makes those of the room in play addresses.
uint8_t *placeOf(uint8_t *base, uint32_t offset) {
  return offset >= reinterpret_cast<uintptr_t>(base) ? reinterpret_cast<uint8_t *>(offset)
                                                     : base + offset;
}

// The model of the file's mesh command; each room of the town has one.
RoomModel modelOf(uint8_t *file) {
  RoomModel model;
  model.cmb = nullptr;
  model.mesh = nullptr;
  uint8_t *const base = file + kRoomBase;
  const uint8_t *command = base;
  while (command[0] != kRoomCommandMesh) {
    if (command[0] == kRoomCommandEnd) {
      return model;
    }
    command += kRoomCommandSize;
  }
  const uint8_t *const mesh = placeOf(base, guest::read<uint32_t>(command, 4));
  model.mesh = mesh;
  const uint8_t *entry = placeOf(base, guest::read<uint32_t>(mesh, 4));
  const bool placed = mesh[0] == kRoomMeshPlaced;
  for (uint32_t axis = 0; axis < 3; ++axis) {
    model.place[axis] = placed ? static_cast<float>(guest::read<int16_t>(entry, axis * 2)) : 0.0F;
  }
  if (placed) {
    entry += kRoomMeshPlace;
  }
  const auto opaque = mesh[1] == 0 ? 0 : guest::read<uint32_t>(entry, 0);
  if (opaque != 0) {
    model.cmb = placeOf(base, opaque);
  }
  return model;
}

// A model of the room, as Room_AddModel makes one in the room in play. A room has place for one,
// and each of the town's has one.
void addModel(uint8_t *room, const RoomModel &from) {
  void *const memory = guest::function<AllocFn>(kHeapAlloc)(kGameHeap, kCmbModelSize, kUntagged);
  if (memory == nullptr) {
    return;
  }
  void *const model = guest::function<ModelNewFn>(kCmbModelInit)(memory);
  guest::write<uint8_t>(model, kCmbModelOwned, 1);
  guest::read<ModelSetFn>(guest::read<uintptr_t>(model, 0))(model, from.cmb);
  void *const scene = guest::function<SceneFn>(kModelSceneGet)();
  void *const drawn = guest::function<SceneAddFn>(kModelSceneAdd)(scene, model, 0);
  guest::write(room, kRoomMesh, from.mesh);
  guest::write(room, kRoomModel, model);
  guest::write(room, kRoomDrawn, drawn);
  guest::write<uint8_t>(room, kRoomModelCount, 1);
}

// Takes out what the section of `own` has past its passages into `other`.
void cutPast(const RoomModel &model, uint16_t own, uint16_t other, Reach reach, town::Exits exits,
             Cuts &cuts) {
  const town::Offset &offset = town::offsetOf(own);
  const float onPlan[3] = {model.place[0] + offset.x, model.place[1] + offset.y,
                           model.place[2] + offset.z};
  for (const town::Passage &passage : town::kPassages) {
    if (passage.entrance >> kEntranceSceneShift != other >> kEntranceSceneShift ||
        !town::joins(passage, own)) {
      continue;
    }
    town::eachSeam(passage, exits, [&](const town::Seam &seam) {
      const uint32_t axis = seam.axis == town::Axis::X ? 0 : 2;
      Side side;
      side.axis = axis;
      side.way = static_cast<float>(passage.way);
      side.line = seam.line - onPlan[axis];
      side.low = seam.low - onPlan[2 - axis];
      side.high = seam.high - onPlan[2 - axis];
      side.reach = reach;
      cutModel(model.cmb, side, cuts);
    });
  }
}

void takeCopy(Cuts &cuts, const uint8_t *room) {
  const void *const model = guest::read<const void *>(room, kRoomModel);
  cuts.copy = model != nullptr ? drawnIndices(model) : nullptr;
}

// The second room's file and model, given back. The game leaves the counts of the animations it
// takes, which the next section's keep if it has none (docs/issues/0195): its rooms in turn are one
// scene's.
void releaseSecondRoom(void *play) {
  uint8_t *const room = secondRoom(play);
  guest::function<RoomFn>(kRoomRelease)(play, room);
  for (uint32_t i = 0; i < kRoomModelSize; i += sizeof(uint32_t)) {
    guest::write<uint32_t>(room, kRoomModel + i, 0);
  }
}

// A room's file whole again, before the room or what is beside it goes: the game keeps a file it
// has let go of, and gives the same one out again.
void restore(Cuts &cuts) {
  putBack(cuts);
  forget(cuts);
}

void hideStandIn(void *play, uint16_t here) {
  const uint8_t *const room = firstRoom(play);
  auto *const file = guest::read<uint8_t *>(room, kRoomFile);
  if (file == nullptr) {
    return;
  }
  const RoomModel model = modelOf(file);
  if (model.cmb != nullptr && startCuts(standIn, model.cmb)) {
    takeCopy(standIn, room);
    cutPast(model, here, next.entrance, Reach::Whole, town::Exits::All, standIn);
  }
}

// Where the picture of a room of the section of `own` is, with that of `here` in play.
void place(const uint8_t *room, uint16_t own, uint16_t here) {
  auto *const drawn = guest::read<void *>(room, kRoomDrawn);
  if (drawn == nullptr) {
    return;
  }
  const RoomModel model = modelOf(guest::read<uint8_t *>(room, kRoomFile));
  const town::Offset &to = town::offsetOf(own);
  const town::Offset &from = town::offsetOf(here);
  guest::write(drawn, kDrawnPlace, model.place[0] + to.x - from.x);
  guest::write(drawn, kDrawnPlace + 0x10, model.place[1] + to.y - from.y);
  guest::write(drawn, kDrawnPlace + 0x20, model.place[2] + to.z - from.z);
}

// The two sections lie over each other past their lines: all on this side is this one's, with its
// own copy of a third they both lead to, and past the line of each way into the next one the next
// one's.
void cutNext(const RoomModel &model, uint16_t here) {
  cutPast(model, next.entrance, here, Reach::Any, town::Exits::IntoOne, reaching);
  for (const town::Passage &passage : town::kPassages) {
    if (town::joins(passage, here) && !town::sameSection(passage.entrance, next.entrance)) {
      cutPast(model, next.entrance, passage.entrance, Reach::Whole, town::Exits::All, reaching);
    }
  }
}

void show(void *play, uint8_t *room, uint8_t *file, uint16_t here) {
  const RoomModel model = modelOf(file);
  if (model.cmb == nullptr || !startCuts(reaching, model.cmb)) {
    return;
  }
  cutNext(model, here);
  addModel(room, model);
  takeCopy(reaching, room);
  place(room, next.entrance, here);
  animateTownRoom(play, room, next.entrance);
  hideStandIn(play, here);
}

void receive(void *play, uint16_t here) {
  if (guest::read<int8_t>(next.job, kFileJobDone) == 0) {
    return;
  }
  const bool read = guest::read<int32_t>(next.job, kFileJobResult) >= 0;
  auto *const file = read ? guest::read<uint8_t *>(next.job, kFileJobData) : nullptr;
  dropJob();
  if (file != nullptr) {
    uint8_t *const room = secondRoom(play);
    guest::write(room, kRoomFile, file);
    show(play, room, file, here);
    askTownObjects(play, file);
  }
}

float squareAway(const town::Passage &passage, float x, float z) {
  const bool byX = passage.axis == town::Axis::X;
  const float along = (byX ? x : z) - static_cast<float>(passage.line);
  const float across = (byX ? z : x) - static_cast<float>(passage.middle);
  return along * along + across * across;
}

// The way out of this section nearest to Link, `kept` a little nearer than it is; 0 for none.
uint16_t nearestWay(const void *player, uint16_t here, uint16_t kept) {
  const town::Offset &offset = town::offsetOf(here);
  const float x = guest::read<float>(player, kActorWorld) + offset.x;
  const float z = guest::read<float>(player, kActorWorld + 8) + offset.z;
  float nearest = __builtin_inff();
  uint16_t way = 0;
  for (const town::Passage &passage : town::kPassages) {
    if (!town::joins(passage, here)) {
      continue;
    }
    float away = squareAway(passage, x, z);
    if (passage.entrance >> kEntranceSceneShift == kept >> kEntranceSceneShift) {
      away *= kKept;
    }
    if (away < nearest) {
      nearest = away;
      way = passage.entrance;
    }
  }
  return way;
}

} // namespace

// Play_Destroy, overridden (hooks.s): a room still coming in goes with the scene it was for.
void destroyPlay(void *play) {
  dropJob();
  dropTownObjects();
  restore(standIn);
  restore(reaching);
  next.entrance = 0;
  destroyPlayGame(play);
  freeTownScenes();
}

bool townRoomReady(uint16_t entrance) {
  return town::sameSection(next.entrance, entrance) && next.job == nullptr &&
         reaching.triangles != nullptr && townObjectsRead();
}

void swapTownRooms(void *play, uint16_t back, uint16_t entrance) {
  // What each is cut for changes with its part: the next one has no copy of a third section, the
  // one in play has.
  restore(standIn);
  restore(reaching);
  auto *const first = reinterpret_cast<uint32_t *>(firstRoom(play));
  auto *const second = reinterpret_cast<uint32_t *>(secondRoom(play));
  for (uint32_t i = kRoomOwn / sizeof(uint32_t); i < kRoomSize / sizeof(uint32_t); ++i) {
    const uint32_t word = first[i];
    first[i] = second[i];
    second[i] = word;
  }
  next.entrance = back;
  const uint8_t *const room = secondRoom(play);
  const RoomModel model = modelOf(guest::read<uint8_t *>(room, kRoomFile));
  if (model.cmb != nullptr && startCuts(reaching, model.cmb)) {
    takeCopy(reaching, room);
    cutNext(model, entrance);
  }
  hideStandIn(play, entrance);
  place(firstRoom(play), entrance, entrance);
  place(secondRoom(play), back, entrance);
}

void askForLastSection(void *play) {
  askTownObjects(play, guest::read<uint8_t *>(secondRoom(play), kRoomFile));
}

void updateTownRooms(void *play) {
  const auto here = guest::read<uint16_t>(kCommonData + kCommonEntrance);
  const void *const player = playerOf(play);
  if (guest::read<uint8_t>(play, kPlayRunning) == 0) {
    return;
  }
  const uint16_t way = townScenesReady() && player != nullptr && town::in(here)
                           ? nearestWay(player, here, next.entrance)
                           : 0;
  if (next.entrance >> kEntranceSceneShift != way >> kEntranceSceneShift) {
    dropJob();
    dropTownObjects();
    restore(standIn);
    if (next.entrance != 0) {
      restore(reaching);
      releaseSecondRoom(play);
    }
    next.entrance = 0;
    if (way != 0) {
      ask(way);
    }
  } else if (next.job != nullptr) {
    receive(play, here);
  }
  readTownObjects();
}

} // namespace z3dmods::mm3d
