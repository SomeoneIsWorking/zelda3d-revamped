#include "town_walk.hpp"

#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "town_fade.hpp"
#include "town_light.hpp"
#include "town_passages.hpp"
#include "town_people.hpp"
#include "town_rooms.hpp"
#include "town_scenes.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_HandleExits, from hooks.s.
uint32_t playerHandleExitsGame(void *play, void *player, void *polygon, int32_t body);
// The game's SurfaceType_GetConveyorSpeed.
uint32_t floorPushGame(void *collision, void *polygon, int32_t body);

namespace {

using ExitIndexFn = uint32_t (*)(void *collision, void *polygon, int32_t body);
using RespawnFn = void (*)(void *play, int32_t mode, int32_t playerParams);

struct Vec {
  float x, y, z;
};

// Where Link was after the last update, on the plan, and in which section.
struct Place {
  uint16_t entrance;
  Vec link;
};

Place last;

// What holds places of the section in play.
constexpr uint32_t kActorPlaces[] = {kActorWorld, kActorHome, kActorPrevPos, kActorFocus};
constexpr uint32_t kCameraPlaces[] = {kCamAt, kCamEye, kCamEyeNext, kCameraPlayerPlace};

// The passage whose line Link went over, until he is over in the next section or back.
const town::Passage *over = nullptr;

uint8_t *playerIn(void *play) {
  return static_cast<uint8_t *>(const_cast<void *>(playerOf(play)));
}

uint16_t entranceNow() {
  return guest::read<uint16_t>(kCommonData + kCommonEntrance);
}

Vec vecAt(const void *base, uint32_t offset) {
  return {guest::read<float>(base, offset), guest::read<float>(base, offset + 4),
          guest::read<float>(base, offset + 8)};
}

void move(void *base, uint32_t offset, const Vec &by) {
  const Vec was = vecAt(base, offset);
  guest::write(base, offset, was.x + by.x);
  guest::write(base, offset + 4, was.y + by.y);
  guest::write(base, offset + 8, was.z + by.z);
}

// A place in the section of `entrance` on the town's plan.
Vec onPlan(const Vec &place, uint16_t entrance) {
  const town::Offset &offset = town::offsetOf(entrance);
  return {place.x + offset.x, place.y + offset.y, place.z + offset.z};
}

// How far past a passage's line a place on the plan is.
float pastLine(const town::Passage &passage, const Vec &place) {
  const float along = passage.axis == town::Axis::X ? place.x : place.z;
  return (along - static_cast<float>(passage.line)) * static_cast<float>(passage.way);
}

// The passage Link went over the line of in the last update. His speed does not tell: a spin or a
// roll moves him by its animation. One coming in walks over the same ground, nearer to the line
// each time.
const town::Passage *crossed(uint16_t here, const Vec &link) {
  if (last.entrance != here) {
    return nullptr;
  }
  for (const town::Passage &passage : town::kPassages) {
    const float across =
        (passage.axis == town::Axis::X ? link.z : link.x) - static_cast<float>(passage.middle);
    const float past = pastLine(passage, link);
    if (town::joins(passage, here) && past > 0.0F && past < town::kStandInDepth &&
        across > -town::kStandInSide && across < town::kStandInSide &&
        past > pastLine(passage, last.link)) {
      return &passage;
    }
  }
  return nullptr;
}

// The exit's entrance on a scene's ground, or 0.
uint16_t entranceOf(void *play, void *polygon, int32_t body) {
  const uint32_t exit = guest::function<ExitIndexFn>(kBgCheckGetExitIndex)(
      static_cast<uint8_t *>(play) + kPlayCollision, polygon, body);
  return exit == 0 ? 0
                   : guest::read<uint16_t>(guest::read<uintptr_t>(play, kPlayExitList) +
                                           (exit - 1) * sizeof(uint16_t));
}

// Whether ground asks for a change of scene that the town does without.
bool isPassage(void *play, void *polygon, int32_t body) {
  return polygon != nullptr && townScenesReady() &&
         town::passageTo(entranceOf(play, polygon, body)) != nullptr;
}

// From one section's own places to the next one's.
Vec shiftBy(uint16_t entrance, uint16_t here) {
  const town::Offset &from = town::offsetOf(here);
  const town::Offset &to = town::offsetOf(entrance);
  return {from.x - to.x, from.y - to.y, from.z - to.z};
}

// The prints left on the way, which lie on the ground of the section left.
void shiftFootprints(uint8_t *in, const Vec &by) {
  constexpr uint32_t kRow = 4 * sizeof(float);
  for (uint32_t i = 0; i < kFootprintCount; ++i) {
    uint8_t *const print = in + kPlayFootprints + i * kFootprintSize;
    if (guest::read<uint32_t>(print, kFootprintActor) == 0) {
      continue;
    }
    move(print, kFootprintPlace, by);
    const float steps[] = {by.x, by.y, by.z};
    uint32_t place = kFootprintMatrix + kRow - sizeof(float);
    for (const float step : steps) {
      guest::write(print, place, guest::read<float>(print, place) + step);
      place += kRow;
    }
  }
}

// Link, those who go along, the prints, the camera and the view.
void shift(void *play, const Vec &by) {
  uint8_t *const in = static_cast<uint8_t *>(play);
  uint8_t *const actors = in + kPlayActorCtx;
  for (uint32_t category = 0; category < kActorCatCount; ++category) {
    auto *actor = guest::read<uint8_t *>(actors, kActorCtxLists + category * kActorListEntrySize +
                                                     kActorListHead);
    for (; actor != nullptr; actor = guest::read<uint8_t *>(actor, kActorNext)) {
      for (const uint32_t place : kActorPlaces) {
        move(actor, place, by);
      }
    }
  }
  move(actors, kActorCtxTargetPlace, by);
  shiftFootprints(in, by);
  uint8_t *const camera = in + kPlayMainCamera;
  for (const uint32_t place : kCameraPlaces) {
    move(camera, place, by);
  }
  move(in + kPlayView, kViewEye, by);
  move(in + kPlayView, kViewAt, by);
}

// Over into the next section, all in this update. What moves is where it was on the plan, but the
// game's own places all change, so the picture between the two ticks is none of both: the frames
// counted one on tell the app that it is a cut.
void cross(void *play, const town::Passage &passage) {
  const uint16_t here = entranceNow();
  const Vec by = shiftBy(passage.entrance, here);
  leaveTownPeople(play);
  swapTownRooms(play, town::back(passage).entrance, passage.entrance);
  enterTownScene(play, passage.entrance);
  holdTownPeople(play);
  beginTownFade(play);
  askForLastSection(play);
  shift(play, by);
  guest::function<RespawnFn>(kPlaySetRespawnPoint)(play, kRespawnModeDown,
                                                   kRespawnPlayerParamsDown);
  guest::write(play, kPlayFrames, guest::read<uint32_t>(play, kPlayFrames) + 1);
}

// Nothing but play under way: no door's change, script, talk or scene of an actor's, whose camera
// would be left without the one who gives it back (night's fall).
bool walks(const void *play) {
  return guest::read<int8_t>(play, kPlayTransitionTrigger) == 0 &&
         guest::read<uint8_t>(play, kPlayCutscene + kCsState) == 0 &&
         guest::read<int16_t>(kCutsceneManagerCsId) < 0 &&
         !textUp(const_cast<void *>(play));
}

} // namespace

// Player_HandleExits, overridden (hooks.s): the town's passages are no exits.
uint32_t playerHandleExits(void *play, void *player, void *polygon, int32_t body) {
  if (player == playerIn(play) && isPassage(play, polygon, body)) {
    return 0;
  }
  return playerHandleExitsGame(play, player, polygon, body);
}

// SurfaceType_GetConveyorSpeed, overridden (hooks.s): the ground of an exit carries Link out by it,
// up the stairs as well; one who stands in a passage of the town stays where he is.
uint32_t floorPush(void *collision, void *polygon, int32_t body) {
  if (isPassage(static_cast<uint8_t *>(collision) - kPlayCollision, polygon, body)) {
    return 0;
  }
  return floorPushGame(collision, polygon, body);
}

void beforeTownWalk(void *play) {
  if (over != nullptr && walks(play) && townRoomReady(over->entrance)) {
    cross(play, *over);
    over = nullptr;
    return;
  }
  bringTownPeople(play);
}

void afterTownWalk(void *play) {
  stepTownLight(play);
  stepTownFade(play);
  const uint8_t *const player = playerIn(play);
  if (!townScenesReady() || player == nullptr) {
    over = nullptr;
    last.entrance = 0;
    return;
  }
  const uint16_t here = entranceNow();
  const Vec link = onPlan(vecAt(player, kActorWorld), here);
  if (over != nullptr && (!town::joins(*over, here) || pastLine(*over, link) <= 0.0F)) {
    over = nullptr;
  }
  if (const town::Passage *const passage = crossed(here, link); passage != nullptr) {
    over = passage;
  }
  last = {.entrance = here, .link = link};
}

} // namespace z3dmods::mm3d
