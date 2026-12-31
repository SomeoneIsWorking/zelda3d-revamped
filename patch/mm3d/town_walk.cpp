#include "town_walk.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

namespace {

using AngleFn = float (*)(uint16_t angle) __attribute__((pcs("aapcs-vfp")));
using StandFn = void (*)(void *player, void *play);

struct Vec {
  float x, y, z;
};

enum class Way : uint8_t { None, Leaving, Arriving };

// What goes over from one section to the next: the camera is kept from Link's place and facing.
struct Walk {
  Way way;
  int16_t yaw;
  uint16_t entrance;
  float speed;
  Vec at;
  Vec eye;
};

Walk walk;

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
          .yaw = guest::read<int16_t>(player, kPlayerYaw),
          .entrance = guest::read<uint16_t>(play, kPlayNextEntrance),
          .speed = guest::read<float>(player, kPlayerSpeed),
          .at = from(vecAt(camera, kCamAt), link),
          .eye = from(vecAt(camera, kCamEye), link)};
}

// The first update of the next section: Link is the player's at once, as fast as he was, and seen
// from where he was seen from.
void arrive(void *play, uint8_t *player) {
  const auto yaw = guest::read<int16_t>(player, kPlayerYaw);
  guest::function<StandFn>(kPlayerSetStanding)(player, play);
  const auto flags = guest::read<uint32_t>(player, kPlayerStateFlags1);
  guest::write<uint32_t>(player, kPlayerStateFlags1, flags & ~kPlayerState1InCutscene);
  guest::write(player, kPlayerSpeed, walk.speed);
  guest::write(player, kActorSpeed, walk.speed);
  guest::write(player, kPlayerYaw, yaw);

  uint8_t *const camera = static_cast<uint8_t *>(play) + kPlayMainCamera;
  const Vec link = vecAt(player, kActorWorld);
  const auto turn = static_cast<uint16_t>(yaw - walk.yaw);
  const Vec eye = placed(link, walk.eye, turn);
  setVec(camera, kCamAt, placed(link, walk.at, turn));
  setVec(camera, kCamEye, eye);
  setVec(camera, kCamEyeNext, eye);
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
  if (walk.way == Way::Leaving) {
    // The old section's last updates have the request up or the play state ended.
    if (guest::read<uint16_t>(kCommonData + kCommonEntrance) != walk.entrance ||
        guest::read<uint8_t>(play, kPlayRunning) == 0) {
      endFade(play);
      return;
    }
    arrive(play, player);
    walk.way = Way::Arriving;
  }
  endFade(play);
  if (guest::read<uint8_t>(play, kPlayTransitionMode) == 0) {
    walk.way = Way::None;
  }
}

} // namespace z3dmods::mm3d
