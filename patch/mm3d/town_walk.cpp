#include "town_walk.hpp"

#include "../common/area_change.hpp"
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

namespace {

typedef float (*AngleFn)(uint16_t angle) __attribute__((pcs("aapcs-vfp")));
using StandFn = void (*)(void *player, void *play);

// The yaw in a direction of pitch, yaw and roll.
constexpr uint32_t kDirYaw = 2;

struct Vec {
  float x, y, z;
};

enum class Way : uint8_t { None, Leaving, Arriving };

// What goes over from one section to the next: the camera is kept from Link's place and facing.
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
  Vec at;
  Vec eye;
};

Walk walk;

// The picture made when the fade is over is on the screen this many updates later.
constexpr uint8_t kShownAfter = 2;
// A next area whose fade does not come on is shown all the same.
constexpr uint8_t kLongestHold = 20;

// The five sections' entrance scenes follow each other.
bool inTown(uint16_t entrance) {
  const uint32_t scene = entrance >> kEntranceSceneShift;
  return scene >= kEntranceSceneTownFirst && scene <= kEntranceSceneTownLast;
}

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

Vec from(const Vec &point, const Vec &origin) {
  return {point.x - origin.x, point.y - origin.y, point.z - origin.z};
}

// `offset` turned by `angle` about the upright axis, from `origin`.
Vec placed(const Vec &origin, const Vec &offset, uint16_t angle) {
  const float sine = guest::function<AngleFn>(kMathSinS)(angle);
  const float cosine = guest::function<AngleFn>(kMathCosS)(angle);
  return {origin.x + offset.x * cosine + offset.z * sine, origin.y + offset.y,
          origin.z + offset.z * cosine - offset.x * sine};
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
         inTown(guest::read<uint16_t>(kCommonData + kCommonEntrance)) &&
         inTown(guest::read<uint16_t>(play, kPlayNextEntrance)) &&
         guest::read<int32_t>(kCommonData + kCommonRespawnFlag) == 0 &&
         guest::read<uint8_t>(play, kPlayCutscene + kCsState) == 0 &&
         (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1Leaving) != 0;
}

void leave(void *play, const uint8_t *player) {
  const uint8_t *const camera = static_cast<const uint8_t *>(play) + kPlayMainCamera;
  const Vec link = vecAt(player, kActorWorld);
  walk = {.way = Way::Leaving,
          .arrived = 0,
          .clear = 0,
          .yaw = guest::read<int16_t>(player, kPlayerYaw),
          .inputYaw = guest::read<int16_t>(camera, kCamInputDir + kDirYaw),
          .cameraYaw = guest::read<int16_t>(camera, kCamDir + kDirYaw),
          .entrance = guest::read<uint16_t>(play, kPlayNextEntrance),
          .speed = guest::read<float>(player, kPlayerSpeed),
          .at = from(vecAt(camera, kCamAt), link),
          .eye = from(vecAt(camera, kCamEye), link)};
}

void keepSpeed(uint8_t *player) {
  guest::write(player, kPlayerSpeed, walk.speed);
  guest::write(player, kActorSpeed, walk.speed);
}

// The first update of the next section: Link is the player's at once, as fast as he was, and seen
// from where he was seen from.
void arrive(void *play, uint8_t *player) {
  const auto yaw = guest::read<int16_t>(player, kPlayerYaw);
  guest::function<StandFn>(kPlayerSetStanding)(player, play);
  const auto flags = guest::read<uint32_t>(player, kPlayerStateFlags1);
  guest::write<uint32_t>(player, kPlayerStateFlags1, flags & ~kPlayerState1InCutscene);
  keepSpeed(player);
  guest::write(player, kPlayerYaw, yaw);

  uint8_t *const camera = static_cast<uint8_t *>(play) + kPlayMainCamera;
  const Vec link = vecAt(player, kActorWorld);
  const auto turn = static_cast<uint16_t>(yaw - walk.yaw);
  const Vec eye = placed(link, walk.eye, turn);
  setVec(camera, kCamAt, placed(link, walk.at, turn));
  setVec(camera, kCamEye, eye);
  setVec(camera, kCamEyeNext, eye);
  guest::write(camera, kCamInputDir + kDirYaw, static_cast<int16_t>(walk.inputYaw + turn));
  guest::write(camera, kCamDir + kDirYaw, static_cast<int16_t>(walk.cameraYaw + turn));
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

void beforeTownWalk(void *play) {
  if (walk.way != Way::None) {
    endFade(play);
  }
}

void afterTownWalk(void *play) {
  uint8_t *const player = playerIn(play);
  if (player == nullptr) {
    return;
  }
  if (walk.way == Way::None) {
    if (options().walkThroughTown != 0 && walksOver(play, player)) {
      leave(play, player);
    }
    return;
  }
  endFade(play);
  if (walk.way == Way::Leaving) {
    if (guest::read<uint8_t>(play, kPlayRunning) == 0) {
      guest::write<uint8_t>(kCommonData + kCommonShowTitleCard, 0);
      holdPicture();
      return;
    }
    // The old section's last updates have the request up.
    if (guest::read<uint16_t>(kCommonData + kCommonEntrance) != walk.entrance) {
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

} // namespace z3dmods::mm3d
