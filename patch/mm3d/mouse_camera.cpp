// The mouse turns the game's own C-stick camera. While a turn is pending the stick does not read
// as neutral, so the player's camera goes to the stick's mode as for the stick. Camera_Follow is
// overridden: its eyeNext is turned around at by the turn first, and the game's limits the turn.
// The game's eases eye toward eyeNext over many ticks, which suits a stick and not a mouse, so what
// is left of the turn is put into eye after it (decomp docs/camera.md).
#include "../common/guest.hpp"
#include "../common/mouse_look.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Camera_Follow, from hooks.s.
int32_t followCameraGame(void *camera);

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

} // namespace

void dropUntakenLook() {
  mouseCamera.frame();
}

// Asked by Input_CStickNeutral (hooks.s): a mouse turn is the stick out of neutral.
bool mouseTurning() {
  return lookPending();
}

// Camera_Follow, overridden (hooks.s).
int32_t followCamera(void *camera) {
  return mouseCamera.follow(camera);
}

} // namespace z3dmods::mm3d
