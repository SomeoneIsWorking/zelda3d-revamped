#include "camera_track.hpp"

#include "motion_blend.hpp"
#include "section_memory.hpp"

#include <cmath>

namespace z3d::app {
namespace {

Vec3 normalized(Vec3 v) {
  const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (length > 0.0F) {
    for (float &component : v) {
      component /= length;
    }
  }
  return v;
}

} // namespace

void CameraTrack::sample(Core::SectionReplay &replay, const Emulator &emulator) {
  Sample sample;
  sample.play = readStart<uint32_t>(replay, addresses_.play);
  if (sample.play == 0) {
    previous_.reset();
    current_.reset();
    return;
  }
  sample.frames = readStart<uint32_t>(replay, sample.play + addresses_.frames);
  const auto active = readStart<int16_t>(replay, sample.play + addresses_.activeCamera);
  if (active < 0 || active >= 4) {
    previous_.reset();
    current_.reset();
    return;
  }
  sample.camera = readStart<uint32_t>(replay, sample.play + addresses_.cameras +
                                                  static_cast<uint32_t>(active) * 4U);
  sample.viewEye = readStart<Vec3>(replay, sample.play + addresses_.viewEye);
  sample.viewAt = readStart<Vec3>(replay, sample.play + addresses_.viewAt);
  sample.viewUp = readStart<Vec3>(replay, sample.play + addresses_.viewUp);
  sample.fovy = readStart<float>(replay, sample.play + addresses_.viewFovy);
  if (sample.camera != 0) {
    sample.cameraEye = readStart<Vec3>(replay, sample.camera + addresses_.cameraEye);
    sample.cameraAt = readStart<Vec3>(replay, sample.camera + addresses_.cameraAt);
  }
  if (sample.camera != 0 && addresses_.function) {
    const CameraFunctionAddresses &picked = *addresses_.function;
    const auto setting = readStart<uint16_t>(replay, sample.camera + picked.cameraSetting);
    const auto mode = readStart<uint16_t>(replay, sample.camera + picked.cameraMode);
    const auto modes = readStart<uint32_t>(
        replay, picked.settings + (setting & 0xFFU) * picked.settingSize + picked.settingModes);
    sample.function =
        readStart<int16_t>(replay, modes + (mode & 0xFFU) * picked.modeSize + picked.modeFunction);
  }
  if (sample.camera != 0 && addresses_.door) {
    sample.animState = readStart<int16_t>(replay, sample.camera + addresses_.door->cameraAnimState);
  }
  if (addresses_.viewUpdateCamera && sample.camera != 0 &&
      readStart<int8_t>(replay, sample.play + *addresses_.viewUpdateCamera) != 0) {
    // The draw ran the camera again: the frame showed the view and camera it left.
    const auto eye = readEnd<Vec3>(emulator, sample.play + addresses_.viewEye);
    const auto at = readEnd<Vec3>(emulator, sample.play + addresses_.viewAt);
    const auto up = readEnd<Vec3>(emulator, sample.play + addresses_.viewUp);
    const auto fovy = readEnd<float>(emulator, sample.play + addresses_.viewFovy);
    const auto cameraEye = readEnd<Vec3>(emulator, sample.camera + addresses_.cameraEye);
    const auto cameraAt = readEnd<Vec3>(emulator, sample.camera + addresses_.cameraAt);
    if (!eye || !at || !up || !fovy || !cameraEye || !cameraAt) {
      previous_.reset();
      current_.reset();
      return;
    }
    sample.viewEye = *eye;
    sample.viewAt = *at;
    sample.viewUp = *up;
    sample.fovy = *fovy;
    sample.cameraEye = *cameraEye;
    sample.cameraAt = *cameraAt;
    sample.drawn = true;
  }
  if (addresses_.shot) {
    const ShotCutAddresses &shot = *addresses_.shot;
    sample.cutsceneEyeShot = readStart<uint16_t>(replay, sample.play + shot.eyeShot);
    sample.cutsceneAtShot = readStart<uint16_t>(replay, sample.play + shot.atShot);
    sample.cutsceneShot = readStart<int32_t>(replay, sample.play + shot.shot);
  }
  if (addresses_.group) {
    sample.eyeGroupType = readStart<uint8_t>(replay, addresses_.group->eyeType);
    sample.atGroupType = readStart<uint8_t>(replay, addresses_.group->atType);
  }
  if (addresses_.distortion) {
    const DistortionAddresses &distortion = *addresses_.distortion;
    sample.distortion = Distortion{
        .target = readStart<std::array<float, 6>>(replay, sample.play + distortion.target),
        .current = readStart<std::array<float, 6>>(replay, sample.play + distortion.current),
        .speed = readStart<float>(replay, sample.play + distortion.speed),
    };
  }
  previous_ = current_;
  current_ = sample;
}

std::optional<std::vector<Core::SectionReplay::Input>>
CameraTrack::inputs(float t, const std::optional<Moved> &player) const {
  if (!previous_ || !current_) {
    return std::nullopt;
  }
  const Sample &from = *previous_;
  const Sample &to = *current_;
  if (from.play != to.play || from.frames + 1 != to.frames || from.camera != to.camera ||
      to.camera == 0 || passedDoor(from, to) || newShot(from, to) || readGroup(from, to)) {
    return std::nullopt;
  }
  const auto [eye, at, up] =
      from.drawn && to.drawn && player
          ? blendCarried({from.cameraEye, from.cameraAt, from.viewUp},
                         {to.cameraEye, to.cameraAt, to.viewUp}, *player, t)
          : Look{.eye = blendOrbit(from.cameraAt, from.cameraEye, to.cameraAt, to.cameraEye, t),
                 .at = lerp(from.cameraAt, to.cameraAt, t),
                 .up = lerp(from.viewUp, to.viewUp, t)};
  // The unshaken points between the ticks, shaken by the newer tick's quake offset.
  Vec3 viewEye = eye;
  Vec3 viewAt = at;
  for (std::size_t i = 0; i < viewEye.size(); ++i) {
    viewEye[i] += to.viewEye[i] - to.cameraEye[i];
    viewAt[i] += to.viewAt[i] - to.cameraAt[i];
  }
  std::vector<Core::SectionReplay::Input> out{
      replayInput(to.play + addresses_.viewEye, viewEye),
      replayInput(to.play + addresses_.viewAt, viewAt),
      replayInput(to.play + addresses_.viewUp, normalized(up)),
      replayInput(to.play + addresses_.viewFovy, lerp(from.fovy, to.fovy, t)),
      replayInput(to.camera + addresses_.cameraEye, eye),
      replayInput(to.camera + addresses_.cameraAt, at),
  };
  if (addresses_.distortion && from.distortion && to.distortion &&
      from.distortion->speed == to.distortion->speed && to.distortion->speed != 0.0F) {
    // The draw's steps (current moved the speed's share toward the target) are linear in the two,
    // so with the blended target and current each projection the draw makes is the blend of the
    // two ticks' own.
    std::array<float, 6> target{};
    std::array<float, 6> current{};
    for (std::size_t i = 0; i < target.size(); ++i) {
      target[i] = lerp(from.distortion->target[i], to.distortion->target[i], t);
      current[i] = lerp(from.distortion->current[i], to.distortion->current[i], t);
    }
    out.push_back(replayInput(to.play + addresses_.distortion->target, target));
    out.push_back(replayInput(to.play + addresses_.distortion->current, current));
  }
  if (addresses_.viewUpdateCamera) {
    // The in-between shows the blended view; the draw does not run the camera again.
    out.push_back(replayInput(to.play + *addresses_.viewUpdateCamera, int8_t{0}));
  }
  return out;
}

bool CameraTrack::passedDoor(const Sample &from, const Sample &to) const {
  if (!addresses_.door) {
    return false;
  }
  const DoorCutAddresses &door = *addresses_.door;
  const auto atFarSide = [&door](const Sample &sample) {
    return sample.function == static_cast<int16_t>(door.doorFunction) &&
           sample.animState == static_cast<int16_t>(door.doorFarSide);
  };
  return atFarSide(to) && !atFarSide(from);
}

bool CameraTrack::newShot(const Sample &from, const Sample &to) {
  return from.cutsceneEyeShot != to.cutsceneEyeShot || from.cutsceneAtShot != to.cutsceneAtShot ||
         from.cutsceneShot != to.cutsceneShot;
}

bool CameraTrack::readGroup(const Sample &from, const Sample &to) const {
  if (!addresses_.group) {
    return false;
  }
  const auto pending = static_cast<uint8_t>(addresses_.group->pending);
  const auto read = [pending](uint8_t fromType, uint8_t toType) {
    return fromType == pending && toType != pending;
  };
  return read(from.eyeGroupType, to.eyeGroupType) || read(from.atGroupType, to.atGroupType);
}

} // namespace z3d::app
