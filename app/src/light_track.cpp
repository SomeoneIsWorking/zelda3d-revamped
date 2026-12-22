#include "light_track.hpp"

#include "section_memory.hpp"

namespace z3d::app {
namespace {

// More nodes than the game's pool holds: a list that long is not one.
constexpr int kMaxLights = 64;

} // namespace

void LightTrack::sample(Core::SectionReplay &replay) {
  const auto play = readStart<uint32_t>(replay, addresses_.play);
  previous_ = play == play_ ? std::move(current_) : decltype(previous_){};
  current_.clear();
  play_ = play;
  if (play == 0) {
    return;
  }
  auto node = readStart<uint32_t>(replay, play + addresses_.list);
  for (int i = 0; node != 0 && i < kMaxLights; ++i) {
    const auto info = readStart<uint32_t>(replay, node + addresses_.info);
    if (info != 0) {
      current_[info] = read(replay, info);
    }
    node = readStart<uint32_t>(replay, node + addresses_.next);
  }
}

LightTrack::Sample LightTrack::read(Core::SectionReplay &replay, uint32_t info) const {
  const auto type = readStart<uint8_t>(replay, info + addresses_.type);
  if (type == addresses_.directional) {
    return {.type = type,
            .direction = readStart<std::array<int8_t, 3>>(replay, info + addresses_.direction),
            .color = readStart<std::array<uint8_t, 3>>(replay, info + addresses_.directionalColor)};
  }
  return {.type = type,
          .position = readStart<Vec3>(replay, info + addresses_.position),
          .color = readStart<std::array<uint8_t, 3>>(replay, info + addresses_.color),
          .radius = readStart<int16_t>(replay, info + addresses_.radius)};
}

LightTrack::Counts LightTrack::inputs(float t, std::vector<Core::SectionReplay::Input> &out) const {
  Counts counts;
  for (const auto &[info, to] : current_) {
    const auto from = previous_.find(info);
    if (from == previous_.end() || from->second.type != to.type) {
      ++counts.unpaired;
      continue;
    }
    ++counts.paired;
    const Sample &was = from->second;
    const bool directional = to.type == addresses_.directional;
    if (was.direction != to.direction) {
      std::array<int8_t, 3> direction{};
      for (std::size_t i = 0; i < direction.size(); ++i) {
        direction[i] = lerpSignedByte(was.direction[i], to.direction[i], t);
      }
      out.push_back(replayInput(info + addresses_.direction, direction));
    }
    if (was.position != to.position) {
      out.push_back(replayInput(info + addresses_.position, lerp(was.position, to.position, t)));
    }
    if (was.color != to.color) {
      std::array<uint8_t, 3> color{};
      for (std::size_t i = 0; i < color.size(); ++i) {
        color[i] = lerpByte(was.color[i], to.color[i], t);
      }
      out.push_back(replayInput(
          info + (directional ? addresses_.directionalColor : addresses_.color), color));
    }
    if (was.radius != to.radius) {
      out.push_back(replayInput(info + addresses_.radius, lerpShort(was.radius, to.radius, t)));
    }
  }
  return counts;
}

} // namespace z3d::app
