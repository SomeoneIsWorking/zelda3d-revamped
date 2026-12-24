// The camera track of frame interpolation (docs/plans/replay-interpolation.md): View_LookAt's
// inputs in the play state's view, blended between two ticks without the quake, with the newer
// tick's quake added back, and the active camera's eye and at, which the draw's own camera update
// starts from. Where the draw runs the camera again, each tick's view and camera are the ones that
// draw left, and the replay's draw does not run it. The view's distortion, which the draw steps,
// is stepped by the replay's draw from the blend of the two ticks' target and current.
#pragma once

#include "core/section_replay.h"
#include "emulator.hpp"
#include "motion_blend.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace z3d::app {

// The active camera's function as Camera_Update picks it, from the manifest's "interpolation"
// table: sCameraSettings by the camera's setting and mode.
struct CameraFunctionAddresses {
  uint32_t cameraSetting; // offsets in a camera
  uint32_t cameraMode;
  uint32_t settings;
  uint32_t settingSize;
  uint32_t settingModes;
  uint32_t modeSize;
  uint32_t modeFunction;
};

// The door cut: Camera_Special9, and its animState once it has put the eye beyond the door.
struct DoorCutAddresses {
  uint32_t cameraAnimState; // offset in a camera
  uint32_t doorFunction;
  uint32_t doorFarSide;
};

// The cutscene shot cut: offsets in the play state of the cutscene's shot (the frames its eye and
// at point lists were handed to the camera, and command 0x97's segment), each changed only as a
// shot starts.
struct ShotCutAddresses {
  uint32_t eyeShot;
  uint32_t atShot;
  uint32_t shot;
};

// The cutscene group cut: the addresses of the cutscene camera's eye and at interpolators' group
// type, and the type an interpolator stamps on a group it has reached but not yet read; the shot
// starts in the tick that reads it.
struct GroupCutAddresses {
  uint32_t eyeType;
  uint32_t atType;
  uint32_t pending;
};

// The view's distortion (hot rooms, under water), stepped in the draw: offsets in the play state
// of its target (orientation then scale, six floats), its current value (the same) and its speed.
struct Distortion {
  std::array<float, 6> target;
  std::array<float, 6> current;
  float speed;
};

struct DistortionAddresses {
  uint32_t target;
  uint32_t current;
  uint32_t speed;
};

// Guest addresses and offsets from the manifest's "interpolation" table.
struct CameraAddresses {
  uint32_t play;    // the global holding the play state's pointer
  uint32_t frames;  // offsets in the play state: its game state's frame count
  uint32_t viewEye; // offsets in the play state
  uint32_t viewAt;
  uint32_t viewUp;
  uint32_t viewFovy;
  uint32_t cameras;
  uint32_t activeCamera;
  uint32_t cameraEye; // offsets in a camera
  uint32_t cameraAt;
  // Offset in the play state of the flag that has the draw run the active camera again.
  std::optional<uint32_t> viewUpdateCamera{};
  // Needed by the door cut.
  std::optional<CameraFunctionAddresses> function{};
  // The cuts a game declares besides a restarted play state and another camera, where found.
  std::optional<DoorCutAddresses> door{};
  std::optional<ShotCutAddresses> shot{};
  std::optional<GroupCutAddresses> group{};
  std::optional<DistortionAddresses> distortion{};
};

class CameraTrack {
public:
  explicit CameraTrack(const CameraAddresses &addresses) : addresses_(addresses) {
  }

  // Takes the tick's camera from the memory the section started from, or, where its draw ran the
  // camera again, from the memory the real section left.
  void sample(Core::SectionReplay &replay, const Emulator &emulator);
  // Whether the draw of the tick sampled last ran the camera again.
  [[nodiscard]] bool cameraDrawn() const {
    return current_ && current_->drawn;
  }
  // The view's inputs a fraction `t` of the way from the previous tick to this one, or nothing at
  // a cut: no previous tick, another play state or camera, or a play state started again (its
  // frame count not one on from the previous tick's: a scene change, warp or respawn), or, where
  // the table names them, the door camera's step to the door's far side, a new cutscene shot or a
  // cutscene camera group read. `player` is where he stood at the two ticks; the camera the draw
  // runs again rides on his head, and so does its blend.
  [[nodiscard]] std::optional<std::vector<Core::SectionReplay::Input>>
  inputs(float t, const std::optional<Moved> &player) const;

private:
  struct Sample {
    uint32_t play = 0;
    uint32_t frames = 0;
    uint32_t camera = 0;
    Vec3 viewEye{};
    Vec3 viewAt{};
    Vec3 viewUp{};
    float fovy = 0.0F;
    Vec3 cameraEye{};
    Vec3 cameraAt{};
    // The active camera's function index, and its animState.
    int16_t function = -1;
    int16_t animState = 0;
    // The draw ran the camera again, and the view and camera are the ones it left.
    bool drawn = false;
    uint16_t cutsceneEyeShot = 0;
    uint16_t cutsceneAtShot = 0;
    int32_t cutsceneShot = 0;
    uint8_t eyeGroupType = 0;
    uint8_t atGroupType = 0;
    // The distortion before the draw steps it.
    std::optional<Distortion> distortion;
  };

  [[nodiscard]] bool passedDoor(const Sample &from, const Sample &to) const;
  [[nodiscard]] static bool newShot(const Sample &from, const Sample &to);
  [[nodiscard]] bool readGroup(const Sample &from, const Sample &to) const;

  CameraAddresses addresses_;
  std::optional<Sample> previous_;
  std::optional<Sample> current_;
};

} // namespace z3d::app
