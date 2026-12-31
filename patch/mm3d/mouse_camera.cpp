// The mouse turns the game's own C-stick camera. While a turn is pending the stick does not read
// as neutral, so the player's camera goes to the stick's mode as for the stick. Camera_Follow is
// overridden: its eyeNext is turned around at by the turn first, and the game's limits the turn.
// The game's eases eye toward eyeNext over many ticks, which suits a stick and not a mouse, so what
// is left of the turn is put into eye after it (decomp docs/camera.md).
#include "../common/guest.hpp"
#include "../common/mouse_look.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "ui_screens.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Camera_Follow and Camera_ChangeMode, from hooks.s.
int32_t followCameraGame(void *camera);
uint32_t changeCameraModeGame(void *camera, uint32_t mode);

namespace {

using DiffToGeoFn = void (*)(void *geo, const void *from, const void *to);
using AddGeoFn = void (*)(void *out, const void *from, const void *geo);
// The game passes floats in VFP registers; the patch is built softfp.
// NOLINTNEXTLINE(modernize-use-using): only a typedef takes the calling convention.
typedef int32_t (*CollideFn)(void *camera, const void *at, void *point, int32_t flags, float radius)
    __attribute__((pcs("aapcs-vfp")));

struct Vec {
  float x;
  float y;
  float z;
};

Vec vecAt(const void *base) {
  return {guest::read<float>(base, 0), guest::read<float>(base, 4), guest::read<float>(base, 8)};
}

void setVec(void *base, Vec to) {
  guest::write(base, 0, to.x);
  guest::write(base, 4, to.y);
  guest::write(base, 8, to.z);
}

// An eye's direction from at.
struct Angles {
  int16_t pitch;
  int16_t yaw;
};

class Orbit {
public:
  Orbit(const void *at, const void *eye) {
    guest::function<DiffToGeoFn>(kVecDiffToGeo)(geo_, at, eye);
  }
  [[nodiscard]] Angles angles() const {
    return {guest::read<int16_t>(geo_, kGeoPitch), guest::read<int16_t>(geo_, kGeoYaw)};
  }
  void aim(Angles to) {
    guest::write<int16_t>(geo_, kGeoPitch, to.pitch);
    guest::write<int16_t>(geo_, kGeoYaw, to.yaw);
  }
  void place(void *eye, const void *at) const {
    guest::function<AddGeoFn>(kVecAddGeo)(eye, at, geo_);
  }

private:
  alignas(4) uint8_t geo_[kVecGeoSize];
};

int16_t clampPitch(int32_t pitch) {
  // Short of straight above or below at, where the yaw has no meaning.
  constexpr int32_t kPitchMax = 0x3C00;
  return static_cast<int16_t>(pitch < -kPitchMax ? -kPitchMax
                                                 : (pitch > kPitchMax ? kPitchMax : pitch));
}

class MouseCamera {
public:
  // Once a frame: a turn that was already pending a frame ago and that no camera took since is
  // dropped (Z-targeting, first person, a cutscene), so it does not land later.
  void frame() {
    if (!ran_ && pending_) {
      (void)takeLook();
    }
    ran_ = false;
    pending_ = lookPending();
  }

  int32_t follow(void *camera) {
    ran_ = true;
    const LookTurn turn = takeLook();
    if (turn.right == 0 && turn.down == 0) {
      return followCameraGame(camera);
    }
    auto *at = static_cast<uint8_t *>(camera) + kCamAt;
    auto *eye = static_cast<uint8_t *>(camera) + kCamEye;
    auto *eyeNext = static_cast<uint8_t *>(camera) + kCamEyeNext;
    Orbit next(at, eyeNext);
    const Angles before = next.angles();
    // The eye goes up for a view turned down; right turns the view right, as the C-stick's right.
    next.aim({clampPitch(before.pitch + turn.down), static_cast<int16_t>(before.yaw - turn.right)});
    next.place(eyeNext, at);
    // The turn as the game's limits leave it is known after its update; eye's own turn starts from
    // where eye is now.
    Orbit seen(at, eye);
    const auto from = vecAt(eye);
    const Vec about = vecAt(at);
    const int32_t result = followCameraGame(camera);

    const Angles after = Orbit(at, eyeNext).angles();
    const auto yaw =
        static_cast<int16_t>(after.yaw - before.yaw - guest::read<int16_t>(camera, kCamYawRate));
    const auto pitch = static_cast<int16_t>(after.pitch - before.pitch -
                                            guest::read<int16_t>(camera, kCamPitchRate));
    const Angles was = seen.angles();
    seen.aim({clampPitch(was.pitch + pitch), static_cast<int16_t>(was.yaw + yaw)});
    Vec turned;
    seen.place(&turned, &about);
    // The game's eased from `from`; eased from `turned` it would be this much further on.
    const float rate =
        (guest::read<float>(camera, kCamEyeRate) - kCameraFollowRateMost * kCameraFollowRateStep) /
        (1.0F - kCameraFollowRateStep);
    const auto eased = vecAt(eye);
    // The game writes what the point hit after it.
    alignas(4) uint8_t point[kCameraCollisionSize];
    setVec(point, {eased.x + (1.0F - rate) * (turned.x - from.x),
                   eased.y + (1.0F - rate / 2.0F) * (turned.y - from.y),
                   eased.z + (1.0F - rate) * (turned.z - from.z)});
    guest::function<CollideFn>(kCameraCheckCollision)(camera, at, point, 0, kCameraCollisionRadius);
    setVec(eye, vecAt(point));
    return result;
  }

private:
  // Camera_Follow ran since the last frame().
  bool ran_ = false;
  // A turn was pending at the last frame().
  bool pending_ = false;
};

constinit MouseCamera mouseCamera;

using NeutralFn = int32_t (*)(void *input);
using CurrentSceneFn = int32_t (*)();
using StopSceneFn = int32_t (*)(int32_t scene);
using FreeOnFn = int32_t (*)();
using FreeChangedFn = void (*)(void *play, int32_t free);

// Modes Player_Update stores over the free camera's (decomp docs/camera.md "The mode the player
// asks for"), where the stick is to turn the view all the same.
bool stickTakes(uint32_t mode) {
  return mode == kCamModeDekuFlower || mode == kCamModeTargetFriend || mode == kCamModeTarget ||
         mode == kCamModeTargetFoe || mode == kCamModeTalk;
}

class FreeOverModes {
public:
  // The mode the player's camera is to have when he asks for `mode`.
  uint32_t of(void *camera, uint32_t mode) {
    if (!stickTakes(mode)) {
      asked_ = mode;
      return mode == kCamModeFree && leaves(camera) ? kCamModeNormal : mode;
    }
    // A target taken, or a talk begun, leaves the free camera as the game has it. While it lasts
    // the stick takes the camera again. In a Deku Flower it has it only while it turns: the game's
    // own camera there swings behind Link, the way he will fly.
    const bool begins = mode != asked_ && mode != kCamModeDekuFlower;
    asked_ = mode;
    auto *play = guest::read<void *>(camera, kCamPlay);
    const auto setting = guest::read<int16_t>(camera, kCamSetting);
    const bool has = (guest::read<uint32_t>(kCameraSettings + setting * kCameraSettingSize) &
                      (1U << kCamModeFree)) != 0;
    if (begins || !has || guest::function<FreeOnFn>(kCameraFreeCameraOn)() != 1) {
      return mode;
    }
    const bool free = guest::read<uint16_t>(camera, kCamMode) == kCamModeFree;
    const bool turns =
        guest::function<NeutralFn>(kCStickNeutral)(static_cast<uint8_t *>(play) + kPlayInput) == 0;
    turned_ = turns ? kTurnRest : (turned_ > 0 ? turned_ - 1 : 0);
    if (mode == kCamModeDekuFlower ? turned_ == 0 : !free && !turns) {
      return mode;
    }
    // Player_Update has just said the free camera ended.
    guest::function<FreeChangedFn>(kCameraFreeModeChanged)(play, 1);
    return kCamModeFree;
  }

private:
  // Zora Link swimming and Goron Link rolling have no targeting mode to leave the free camera for:
  // L leaves it for the camera behind him.
  static bool leaves(void *camera) {
    auto *play = guest::read<void *>(camera, kCamPlay);
    const void *player = playerOf(play);
    if (player == nullptr || (guest::read<uint32_t>(play, kPlayInputPressed) & kButtonL) == 0) {
      return false;
    }
    const auto form = guest::read<uint8_t>(player, kPlayerForm);
    const auto action = guest::read<uint32_t>(player, kPlayerAction);
    const bool swims =
        form == kPlayerFormZora &&
        (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1Swimming) != 0;
    if (!swims && action != kPlayerActionGoronRoll) {
      return false;
    }
    guest::function<FreeChangedFn>(kCameraFreeModeChanged)(play, 0);
    return true;
  }

  // Updates a turn outlasts its last movement: a mouse's and a finger's come with gaps.
  static constexpr int32_t kTurnRest = 10;

  uint32_t asked_ = 0;
  int32_t turned_ = 0;
};

constinit FreeOverModes freeOverModes;

} // namespace

// The view Link plays the ocarina in is a scene of his own, which the C-stick or the mouse ends for
// the free camera. A script's, or a lesson's, stays.
void freeOcarinaView(void *play) {
  const void *player = playerOf(play);
  if (player == nullptr || screens::active() != screens::at(kUiScreenOcarina) ||
      guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0 ||
      guest::function<NeutralFn>(kCStickNeutral)(static_cast<uint8_t *>(play) + kPlayInput) != 0) {
    return;
  }
  const int32_t scene = guest::read<int8_t>(player, kPlayerCsId);
  if (scene >= 0 && guest::function<CurrentSceneFn>(kCutsceneManagerGetCurrent)() == scene) {
    guest::function<StopSceneFn>(kCutsceneManagerStop)(scene);
  }
}

void dropUntakenLook() {
  mouseCamera.frame();
}

// Asked by Input_CStickNeutral (hooks.s): a mouse turn is the stick out of neutral.
bool mouseTurning() {
  return lookPending();
}

// Camera_ChangeMode, overridden (hooks.s): the player's camera alone.
uint32_t changeCameraMode(void *camera, uint32_t mode) {
  const auto *play = guest::read<const uint8_t *>(camera, kCamPlay);
  const bool players = play != nullptr && camera == play + kPlayMainCamera;
  return changeCameraModeGame(camera, players ? freeOverModes.of(camera, mode) : mode);
}

// Camera_Follow, overridden (hooks.s).
int32_t followCamera(void *camera) {
  return mouseCamera.follow(camera);
}

} // namespace z3dmods::mm3d
