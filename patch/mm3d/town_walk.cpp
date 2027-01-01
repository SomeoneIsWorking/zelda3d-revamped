#include "town_walk.hpp"

#include "../common/area_change.hpp"
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "town_passages.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_HandleExits, from hooks.s.
uint32_t playerHandleExitsGame(void *play, void *player, void *polygon, int32_t body);
// The game's SurfaceType_GetConveyorSpeed.
uint32_t floorPushGame(void *collision, void *polygon, int32_t body);
// The game's Cutscene_HandleEntranceTriggers.
void startEntranceSceneGame(void *play);

namespace {

using StandFn = void (*)(void *player, void *play);
using ExitIndexFn = uint32_t (*)(void *collision, void *polygon, int32_t body);

// The yaw in a direction of pitch, yaw and roll.
constexpr uint32_t kDirYaw = 2;

struct Vec {
  float x, y, z;
};

enum class Way : uint8_t { None, Leaving, Arriving };

// What goes over from one section to the next: Link's and the camera's places on the town's plan.
struct Walk {
  Way way;
  // Updates since he arrived, and since the fade was over.
  uint8_t arrived;
  uint8_t clear;
  int16_t yaw;
  int16_t inputYaw;
  int16_t cameraYaw;
  uint16_t entrance;
  float speed;
  Vec link;
  Vec at;
  Vec eye;
};

Walk walk;

// Where Link was after the last update, on the plan, and in which section.
struct Place {
  uint16_t entrance;
  Vec link;
};

Place last;

// The picture made when the fade is over is on the screen this many updates later.
constexpr uint8_t kShownAfter = 2;
// A next area whose fade does not come on is shown all the same.
constexpr uint8_t kLongestHold = 20;

uint8_t *playerIn(void *play) {
  return static_cast<uint8_t *>(const_cast<void *>(playerOf(play)));
}

Vec vecAt(const void *base, uint32_t offset) {
  return {guest::read<float>(base, offset), guest::read<float>(base, offset + 4),
          guest::read<float>(base, offset + 8)};
}

void setVec(void *base, uint32_t offset, const Vec &value) {
  guest::write(base, offset, value.x);
  guest::write(base, offset + 4, value.y);
  guest::write(base, offset + 8, value.z);
}

// A place in the section of `entrance` on the town's plan, and back.
Vec onPlan(const Vec &place, uint16_t entrance) {
  const town::Offset &offset = town::offsetOf(entrance);
  return {place.x + offset.x, place.y + offset.y, place.z + offset.z};
}

Vec offPlan(const Vec &place, uint16_t entrance) {
  const town::Offset &offset = town::offsetOf(entrance);
  return {place.x - offset.x, place.y - offset.y, place.z - offset.z};
}

float along(town::Axis axis, const Vec &place) {
  return axis == town::Axis::X ? place.x : place.z;
}

// How far past a passage's line a place on the plan is.
float pastLine(const town::Passage &passage, const Vec &place) {
  return (along(passage.axis, place) - static_cast<float>(passage.line)) *
         static_cast<float>(passage.way);
}

// Whether Link is past the line and was nearer to it an update ago; one coming in walks over the
// same ground. His speed does not tell: a spin or a roll moves him by its animation.
bool passes(const uint8_t *player, const town::Passage &passage) {
  const auto here = guest::read<uint16_t>(kCommonData + kCommonEntrance);
  const float past = pastLine(passage, onPlan(vecAt(player, kActorWorld), here));
  return past >= 0.0F && last.entrance == here && past > pastLine(passage, last.link);
}

// The exit's entrance on a scene's ground, or 0.
uint16_t entranceOf(void *play, void *polygon, int32_t body) {
  const uint32_t exit = guest::function<ExitIndexFn>(kBgCheckGetExitIndex)(
      static_cast<uint8_t *>(play) + kPlayCollision, polygon, body);
  return exit == 0 ? 0
                   : guest::read<uint16_t>(guest::read<uintptr_t>(play, kPlayExitList) +
                                           (exit - 1) * sizeof(uint16_t));
}

// The passage whose stand-in of the next section Link walks in, its exit's ground behind him: the
// game takes no exit while he is in the air, and a leap clears that ground.
const town::Passage *leaptOver(const uint8_t *player) {
  const auto here = guest::read<uint16_t>(kCommonData + kCommonEntrance);
  const Vec place = onPlan(vecAt(player, kActorWorld), here);
  for (const town::Passage &passage : town::kPassages) {
    const float across =
        (passage.axis == town::Axis::X ? place.z : place.x) - static_cast<float>(passage.middle);
    const float past = pastLine(passage, place);
    if (passage.entrance >> kEntranceSceneShift != here >> kEntranceSceneShift && past > 0.0F &&
        past < town::kStandInDepth && across > -town::kStandInSide && across < town::kStandInSide &&
        passes(player, passage)) {
      return &passage;
    }
  }
  return nullptr;
}

// The ground of the scene's exit by a passage; nullptr in a section without it.
void *exitGround(void *play, const town::Passage &passage) {
  const void *const header = guest::read<const void *>(play, kPlayCollision);
  auto *const polygons = guest::read<uint8_t *>(header, kCollisionPolygons);
  const uint32_t count = guest::read<uint16_t>(header, kCollisionPolygonCount);
  for (uint32_t i = 0; i < count; ++i) {
    uint8_t *const polygon = polygons + i * kCollisionPolygonSize;
    if (entranceOf(play, polygon, kCollisionSceneBody) == passage.entrance) {
      return polygon;
    }
  }
  return nullptr;
}

// The fade is over at once and never seen; another kind of transition runs as it does.
void endFade(void *play) {
  uint8_t *const fade = static_cast<uint8_t *>(play) + kPlayTransition;
  const auto mode = guest::read<uint8_t>(play, kPlayTransitionMode);
  if (mode == kTransitionModeRunning &&
      guest::read<uint32_t>(fade, kTransitionDraw) == kTransitionFadeDraw) {
    guest::write<uint8_t>(fade, kFadeDone, 1);
    guest::write<uint8_t>(fade, kFadeAlpha, 0);
  }
}

// An exit of the town into the town, walked through: no warp, no fall and no script.
bool walksOver(const void *play, const uint8_t *player) {
  return guest::read<int8_t>(play, kPlayTransitionTrigger) != 0 &&
         town::in(guest::read<uint16_t>(kCommonData + kCommonEntrance)) &&
         town::passageTo(guest::read<uint16_t>(play, kPlayNextEntrance)) != nullptr &&
         guest::read<int32_t>(kCommonData + kCommonRespawnFlag) == 0 &&
         guest::read<uint8_t>(play, kPlayCutscene + kCsState) == 0 &&
         (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1Leaving) != 0;
}

// Where he and the camera are as the old section's picture is made.
void follow(const void *play, const uint8_t *player) {
  const uint8_t *const camera = static_cast<const uint8_t *>(play) + kPlayMainCamera;
  const auto here = guest::read<uint16_t>(kCommonData + kCommonEntrance);
  walk.link = onPlan(vecAt(player, kActorWorld), here);
  walk.at = onPlan(vecAt(camera, kCamAt), here);
  walk.eye = onPlan(vecAt(camera, kCamEye), here);
  walk.inputYaw = guest::read<int16_t>(camera, kCamInputDir + kDirYaw);
  walk.cameraYaw = guest::read<int16_t>(camera, kCamDir + kDirYaw);
}

void leave(void *play, const uint8_t *player) {
  walk.way = Way::Leaving;
  walk.arrived = 0;
  walk.clear = 0;
  walk.yaw = guest::read<int16_t>(player, kPlayerYaw);
  walk.entrance = guest::read<uint16_t>(play, kPlayNextEntrance);
  walk.speed = guest::read<float>(player, kPlayerSpeed);
  follow(play, player);
}

void keepSpeed(uint8_t *player) {
  guest::write(player, kPlayerSpeed, walk.speed);
  guest::write(player, kActorSpeed, walk.speed);
}

// A passage narrower on its other side takes Link and the camera in between its walls.
void squeeze(const town::Passage &passage) {
  float Vec::*const across = passage.axis == town::Axis::X ? &Vec::z : &Vec::x;
  const float was = walk.link.*across;
  const auto low = static_cast<float>(passage.low);
  const auto high = static_cast<float>(passage.high);
  const float moved = (was < low ? low : was > high ? high : was) - was;
  walk.link.*across += moved;
  walk.at.*across += moved;
  walk.eye.*across += moved;
}

// The first update of the next section: Link is the player's at once, where he was, as fast and
// facing as he was, and seen from where he was seen from.
void arrive(void *play, uint8_t *player) {
  guest::function<StandFn>(kPlayerSetStanding)(player, play);
  const auto flags = guest::read<uint32_t>(player, kPlayerStateFlags1);
  guest::write<uint32_t>(player, kPlayerStateFlags1, flags & ~kPlayerState1InCutscene);
  keepSpeed(player);
  squeeze(*town::passageTo(walk.entrance));
  const Vec link = offPlan(walk.link, walk.entrance);
  setVec(player, kActorWorld, link);
  setVec(player, kActorPrevPos, link);
  // Link's own is where his last update left him, and his steps are swept from there.
  setVec(player, kActorHome, link);
  guest::write(player, kPlayerYaw, walk.yaw);
  guest::write(player, kActorWorld + kPosRotYaw, walk.yaw);
  guest::write(player, kActorShape + kDirYaw, walk.yaw);

  uint8_t *const camera = static_cast<uint8_t *>(play) + kPlayMainCamera;
  const Vec eye = offPlan(walk.eye, walk.entrance);
  setVec(camera, kCamAt, offPlan(walk.at, walk.entrance));
  setVec(camera, kCamEye, eye);
  setVec(camera, kCamEyeNext, eye);
  guest::write(camera, kCamInputDir + kDirYaw, walk.inputYaw);
  guest::write(camera, kCamDir + kDirYaw, walk.cameraYaw);
}

// Whether the next section, with no fade over it, is on the screen.
bool shown(const void *play) {
  const bool fades = guest::read<uint8_t>(play, kPlayTransitionMode) != 0 ||
                     guest::read<int8_t>(play, kPlayTransitionTrigger) != 0;
  if (!fades) {
    ++walk.clear;
  }
  return walk.clear > kShownAfter || ++walk.arrived > kLongestHold;
}

// The old section's last picture stays up while the next one loads.
void holdPicture() {
  slotLink().loading = kLoadingHeld;
}

} // namespace

// Player_HandleExits, overridden (hooks.s): a way over into the next section of the town lets Link
// go on to the passage's line, which the ground that asks for the change begins well before.
uint32_t playerHandleExits(void *play, void *player, void *polygon, int32_t body) {
  if (options().walkThroughTown != 0 && player == playerIn(play) &&
      town::in(guest::read<uint16_t>(kCommonData + kCommonEntrance)) && polygon != nullptr) {
    const auto *const link = static_cast<const uint8_t *>(player);
    if (const uint16_t entrance = entranceOf(play, polygon, body); entrance != 0) {
      const town::Passage *passage = town::passageTo(entrance);
      if (passage != nullptr && !passes(link, *passage)) {
        return 0;
      }
    } else if (const town::Passage *passage = leaptOver(link); passage != nullptr) {
      if (void *const ground = exitGround(play, *passage); ground != nullptr) {
        return playerHandleExitsGame(play, player, ground, kCollisionSceneBody);
      }
    }
  }
  return playerHandleExitsGame(play, player, polygon, body);
}

// SurfaceType_GetConveyorSpeed, overridden (hooks.s): the ground of an exit carries Link out by it,
// up the stairs as well; one who stands in a passage of the town stays where he is.
uint32_t floorPush(void *collision, void *polygon, int32_t body) {
  if (options().walkThroughTown != 0 && polygon != nullptr &&
      town::in(guest::read<uint16_t>(kCommonData + kCommonEntrance)) &&
      town::passageTo(entranceOf(static_cast<uint8_t *>(collision) - kPlayCollision, polygon,
                                 body)) != nullptr) {
    return 0;
  }
  return floorPushGame(collision, polygon, body);
}

// Cutscene_HandleEntranceTriggers, overridden (hooks.s): a section walked into starts no look round
// and names no place; the look is left for a visit that begins there.
void startEntranceScene(void *play) {
  if (walk.way != Way::Leaving) {
    startEntranceSceneGame(play);
  }
}

void beforeTownWalk(void *play) {
  if (walk.way != Way::None) {
    endFade(play);
  }
}

namespace {

void step(void *play, uint8_t *player) {
  if (walk.way == Way::None) {
    if (options().walkThroughTown != 0 && walksOver(play, player)) {
      leave(play, player);
    }
    return;
  }
  endFade(play);
  if (walk.way == Way::Leaving) {
    if (guest::read<uint8_t>(play, kPlayRunning) == 0) {
      holdPicture();
      return;
    }
    // The old section's last updates have the request up.
    if (guest::read<uint16_t>(kCommonData + kCommonEntrance) != walk.entrance) {
      follow(play, player);
      return;
    }
    arrive(play, player);
    walk.way = Way::Arriving;
  } else if (guest::read<uint8_t>(player, kPlayerCsAction) == 0 &&
             (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1InCutscene) == 0) {
    // Standing, from which he sets off, brakes him.
    keepSpeed(player);
  }
  if (shown(play)) {
    walk.way = Way::None;
  } else {
    holdPicture();
  }
}

} // namespace

void afterTownWalk(void *play) {
  uint8_t *const player = playerIn(play);
  if (player == nullptr) {
    return;
  }
  step(play, player);
  const auto here = guest::read<uint16_t>(kCommonData + kCommonEntrance);
  if (town::in(here)) {
    last = {.entrance = here, .link = onPlan(vecAt(player, kActorWorld), here)};
  }
}

} // namespace z3dmods::mm3d
