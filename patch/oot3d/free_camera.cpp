// Right-stick free camera: after the game's own camera update, the C-stick, and the mouse through
// the slot link, orbit the eye around the game's look-at point. The game keeps its at, quake,
// water and setting changes; the orbit holds only while the game runs Link's follow camera (a
// ledge's pull-up and the scene-directed Normal2 included), so Z-targeting, first person, talking, climbing, horses, cutscenes
// and fixed or scripted settings hand control back.
// It replaces The One Screen's orbit camera, whose hook hooks.s takes back.
#include "../common/cstick.hpp"
#include "../common/guest.hpp"
#include "../common/mouse_look.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Camera_Update, from hooks.s.
void cameraGame(void *out, void *camera);

namespace {

struct Vec3 {
  float x;
  float y;
  float z;
};

struct Angles {
  int16_t pitch;
  int16_t yaw;
  int16_t roll;
};

using BgCheckFn = int32_t (*)(void *camera, const Vec3 *from, void *colChk);
using LookAtFn = void (*)(void *view, Vec3 *eye, Vec3 *at, Vec3 *up);

constexpr float kTau = 6.2831853F;
constexpr float kBinangToRadians = kTau / 65536.0F;

// sin(x) for x in [-pi, pi], odd polynomial on [-pi/2, pi/2] with the rest folded in.
float sine(float x) {
  constexpr float kHalfPi = kTau / 4.0F;
  if (x > kHalfPi) {
    x = kTau / 2.0F - x;
  } else if (x < -kHalfPi) {
    x = -kTau / 2.0F - x;
  }
  const float x2 = x * x;
  return x * (1.0F +
              x2 * (-1.0F / 6.0F + x2 * (1.0F / 120.0F + x2 * (-1.0F / 5040.0F + x2 / 362880.0F))));
}

float sinS(int16_t angle) {
  return sine(static_cast<float>(angle) * kBinangToRadians);
}

float cosS(int16_t angle) {
  return sinS(static_cast<int16_t>(angle + 0x4000));
}

float squareRoot(float value) {
  float out = 0.0F;
  asm("vsqrt.f32 %0, %1" : "=t"(out) : "t"(value));
  return out;
}

Vec3 readVec(const void *base, uint32_t offset) {
  return {guest::read<float>(base, offset), guest::read<float>(base, offset + 4),
          guest::read<float>(base, offset + 8)};
}

void writeVec(void *base, uint32_t offset, const Vec3 &value) {
  guest::write<float>(base, offset, value.x);
  guest::write<float>(base, offset + 4, value.y);
  guest::write<float>(base, offset + 8, value.z);
}

Vec3 minus(const Vec3 &a, const Vec3 &b) {
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 plus(const Vec3 &a, const Vec3 &b) {
  return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 scaled(const Vec3 &a, float factor) {
  return {a.x * factor, a.y * factor, a.z * factor};
}

float dot(const Vec3 &a, const Vec3 &b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(const Vec3 &a, const Vec3 &b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float length(const Vec3 &a) {
  return squareRoot(dot(a, a));
}

// The view's right and level up for a look along `forward`; false when it looks straight up or down.
bool levelBasis(const Vec3 &forward, Vec3 *right, Vec3 *up) {
  const Vec3 side = cross(forward, {0.0F, 1.0F, 0.0F});
  const float sideLength = length(side);
  const float forwardLength = length(forward);
  if (sideLength < 1e-4F * forwardLength) {
    return false;
  }
  *right = scaled(side, 1.0F / sideLength);
  *up = scaled(cross(*right, forward), 1.0F / forwardLength);
  return true;
}

// The up vector for a look along `forward` with the roll `gameUp` has about the game's own look
// along `gameForward`. Camera_Update makes its up from its own eye-to-at pitch and yaw plus the
// roll (Camera_CalcUpFromPitchYawRoll), so the game's up only fits the game's direction: kept for
// the orbit's direction it tilts the picture once the two differ.
Vec3 rolledUp(const Vec3 &forward, const Vec3 &gameForward, const Vec3 &gameUp) {
  Vec3 right;
  Vec3 up;
  if (!levelBasis(forward, &right, &up)) {
    return gameUp;
  }
  Vec3 gameRight;
  Vec3 gameLevelUp;
  if (!levelBasis(gameForward, &gameRight, &gameLevelUp)) {
    return up;
  }
  const float rollSine = dot(gameUp, gameRight);
  const float rollCosine = dot(gameUp, gameLevelUp);
  const float size = squareRoot(rollSine * rollSine + rollCosine * rollCosine);
  if (size < 1e-6F) {
    return up;
  }
  return plus(scaled(up, rollCosine / size), scaled(right, rollSine / size));
}

class FreeCamera {
public:
  // `step` is false when the game redoes the update for a draw: the stick moves the orbit once a
  // frame.
  void update(Angles *out, void *camera, bool step) {
    cameraGame(out, camera);
    // Taken every frame, so a turn made while the orbit cannot follow it is dropped.
    const LookTurn look = step ? takeLook() : LookTurn{};
    // Centred where ir:rst cannot be opened: the mouse still turns the camera.
    StickPosition stick;
    (void)cstick_.read(&stick);
    if (!options().freeCamera || !eligible(camera)) {
      engaged_ = false;
      return;
    }
    // Master Quest's world is mirrored.
    const bool mirrored = guest::read<uint8_t>(kSaveContext + kSaveMasterQuest) != 0;
    const int32_t x = turn(stick.x, options().freeCameraInvertX != mirrored);
    const int32_t y = turn(stick.y, options().freeCameraInvertY);
    const bool stickMoved = x * x + y * y > kDeadzone * kDeadzone;
    const bool moved = stickMoved || look.right != 0 || look.down != 0;
    const Vec3 at = readVec(camera, kCamAt);
    const Vec3 gameEye = readVec(camera, kCamEye);
    const float gameDistance = guest::read<float>(camera, kCamDist);
    if (!engaged_) {
      if (!moved || !step) {
        return;
      }
      engaged_ = true;
      pitch_ = clampPitch(guest::read<int16_t>(camera, kCamDir));
      yaw_ = guest::read<int16_t>(camera, kCamDir + 2);
      distance_ = gameDistance;
      reach_ = gameDistance;
    }
    if (step) {
      if (stickMoved) {
        yaw_ = static_cast<int16_t>(yaw_ - x * kYawSpeed);
        pitch_ = clampPitch(pitch_ + y * kPitchSpeed);
      }
      yaw_ = static_cast<int16_t>(yaw_ - turn(look.right, mirrored));
      pitch_ = clampPitch(pitch_ - look.down);
      // The game steers its own radius from our eye toward its setting's range: follow it.
      if (gameDistance >= kDistanceMin && gameDistance <= kDistanceMax) {
        distance_ += (gameDistance - distance_) * kDistanceFollow;
      }
    }
    place(camera, at, gameEye, step);
    out->pitch = pitch_;
    out->yaw = yaw_;
    out->roll = 0;
    guest::write<int16_t>(camera, kCamDir, pitch_);
    guest::write<int16_t>(camera, kCamDir + 2, yaw_);
    guest::write<int16_t>(camera, kCamDir + 4, 0);
    guest::write<int16_t>(camera, kCamInputDir, pitch_);
    guest::write<int16_t>(camera, kCamInputDir + 2, yaw_);
    guest::write<int16_t>(camera, kCamInputDir + 4, 0);
  }

private:
  static constexpr int32_t kDeadzone = 20;
  static constexpr int32_t kYawSpeed = 5;
  static constexpr int32_t kPitchSpeed = 4;
  // camDir.x: negative looks down at Link from above, positive up from below.
  static constexpr int32_t kPitchMin = -0x3000;
  static constexpr int32_t kPitchMax = 0x1400;
  static constexpr float kDistanceMin = 40.0F;
  static constexpr float kDistanceMax = 800.0F;
  static constexpr float kDistanceFollow = 0.12F;
  static constexpr float kReachEase = 0.25F;

  static int32_t turn(int32_t value, bool inverted) {
    return inverted ? -value : value;
  }

  static int16_t clampPitch(int32_t pitch) {
    return static_cast<int16_t>(pitch < kPitchMin ? kPitchMin
                                                  : (pitch > kPitchMax ? kPitchMax : pitch));
  }

  // The camera function the game runs for this setting and mode, as Camera_Update picks it.
  static int16_t cameraFunction(void *camera) {
    const uint32_t setting = guest::read<uint16_t>(camera, kCamSetting) & 0xFFU;
    const uint32_t mode = guest::read<uint16_t>(camera, kCamMode) & 0xFFU;
    const uintptr_t entry = kCameraSettings + setting * kCameraSettingSize;
    if ((guest::read<uint32_t>(entry + kCameraSettingValidModes) & (1U << mode)) == 0) {
      return -1;
    }
    return guest::read<int16_t>(guest::read<uintptr_t>(entry + kCameraSettingModes) +
                                mode * kCameraModeSize + kCameraModeFunction);
  }

  // Link's own follow camera, on the ground (Normal2 where the scene's camera data sets its
  // direction), in a jump or pulling up onto a ledge; every other function frames something.
  static bool follows(int16_t function) {
    return function == kCamFuncNorm1 || function == kCamFuncNorm2 || function == kCamFuncJump1 ||
           function == kCamFuncUniq1;
  }

  static bool eligible(void *camera) {
    auto *play = reinterpret_cast<void *>(guest::read<uintptr_t>(camera, kCamPlay));
    if (play == nullptr || guest::read<uintptr_t>(camera, kCamPlayer) == 0) {
      return false;
    }
    if (guest::read<int16_t>(play, kPlayActiveCamera) != 0 ||
        guest::read<uintptr_t>(play, kPlayCameras) != reinterpret_cast<uintptr_t>(camera)) {
      return false;
    }
    if (guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0 ||
        guest::read<int8_t>(play, kPlayTransitionTrigger) != 0) {
      return false;
    }
    return guest::read<int16_t>(camera, kCamStatus) == kCamStatActive &&
           follows(cameraFunction(camera));
  }

  // The eye on the orbit, kept in front of walls; the view gets the game's quake offset on top.
  void place(void *camera, const Vec3 &at, const Vec3 &gameEye, bool step) {
    auto *play = reinterpret_cast<uint8_t *>(guest::read<uintptr_t>(camera, kCamPlay));
    auto *view = play + kPlayView;
    const Vec3 shakeEye = minus(readVec(view, kViewEye), gameEye);
    const Vec3 shakeAt = minus(readVec(view, kViewAt), at);
    const float horizontal = cosS(pitch_);
    const Vec3 back = {-horizontal * sinS(yaw_), -sinS(pitch_), -horizontal * cosS(yaw_)};
    // Camera_BGCheckInfo reads only pos; it writes the rest.
    alignas(4) uint8_t colChk[kColChkSize];
    const Vec3 orbit = plus(at, scaled(back, distance_));
    writeVec(colChk, kColChkPos, orbit);
    guest::function<BgCheckFn>(kCameraBgCheck)(camera, &at, colChk);
    // In at once when something is in the way, out again gradually.
    const float clear = length(minus(readVec(colChk, kColChkPos), at));
    if (step) {
      reach_ = clear < reach_ ? clear : reach_ + (clear - reach_) * kReachEase;
    }
    const Vec3 eye = plus(at, scaled(back, reach_ < clear ? reach_ : clear));
    // eyeNext is the eye before collision: the game measures its radius from it.
    writeVec(camera, kCamEye, eye);
    writeVec(camera, kCamEyeNext, orbit);
    Vec3 viewEye = plus(eye, shakeEye);
    Vec3 viewAt = plus(at, shakeAt);
    const Vec3 gameForward = minus(readVec(view, kViewAt), readVec(view, kViewEye));
    Vec3 up = rolledUp(minus(viewAt, viewEye), gameForward, readVec(view, kViewUp));
    guest::function<LookAtFn>(kViewLookAt)(view, &viewEye, &viewAt, &up);
  }

  CStick cstick_;
  bool engaged_ = false;
  int16_t pitch_ = 0;
  int16_t yaw_ = 0;
  // The orbit's radius, and how much of it is in use while something is in the way.
  float distance_ = 0.0F;
  float reach_ = 0.0F;
};

constinit FreeCamera freeCamera;

} // namespace

// Camera_Update, overridden. Play_Update runs it for every camera and Gameplay_Draw again for the
// active one; the orbit steps once a frame, in Play_Update's.
void updateCamera(void *out, void *camera) {
  auto *play = reinterpret_cast<void *>(guest::read<uintptr_t>(camera, kCamPlay));
  if (play == nullptr ||
      guest::read<uintptr_t>(reinterpret_cast<uintptr_t>(play) + kPlayCameras +
                             guest::read<int16_t>(play, kPlayActiveCamera) * sizeof(uint32_t)) !=
          reinterpret_cast<uintptr_t>(camera)) {
    cameraGame(out, camera);
    return;
  }
  freeCamera.update(static_cast<Angles *>(out), camera, playUpdating());
}

} // namespace z3dmods::oot3d
