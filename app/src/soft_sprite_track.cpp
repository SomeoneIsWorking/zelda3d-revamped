#include "soft_sprite_track.hpp"

#include "section_memory.hpp"

#include <stdexcept>
#include <utility>

namespace z3d::app {
namespace {

// More records than the game's pool holds: a list that long is not one.
constexpr int kMaxEffects = 512;

} // namespace

SoftSpriteTrack::SoftSpriteTrack(SoftSpriteAddresses addresses) : addresses_(std::move(addresses)) {
  const std::vector<uint32_t> &pairs = addresses_.blendedRegs;
  if (pairs.size() % 2 != 0) {
    throw std::runtime_error("\"interpolation\" wants type and reg pairs in soft_sprite_regs");
  }
  for (std::size_t i = 0; i < pairs.size(); i += 2) {
    std::vector<uint32_t> &regs = regs_[static_cast<uint8_t>(pairs[i])];
    if (regs.size() == kMaxRegs) {
      throw std::runtime_error("\"interpolation\" names too many regs of one soft sprite type");
    }
    regs.push_back(pairs[i + 1]);
  }
}

void SoftSpriteTrack::sample(Core::SectionReplay &replay) {
  previous_ = std::move(current_);
  current_.clear();
  auto record = readStart<uint32_t>(replay, addresses_.head + addresses_.next);
  for (int i = 0; record != 0 && record != addresses_.tail && i < kMaxEffects; ++i) {
    Sample sample{
        .type = readStart<uint8_t>(replay, record + addresses_.type),
        .life = readStart<int16_t>(replay, record + addresses_.life),
        .update = readStart<uint32_t>(replay, record + addresses_.update),
        .vector = readStart<Vec3>(replay, record + addresses_.vector),
        .position = readStart<Vec3>(replay, record + addresses_.position),
    };
    if (const auto regs = regs_.find(sample.type); regs != regs_.end()) {
      for (std::size_t r = 0; r < regs->second.size(); ++r) {
        sample.regs[r] = readStart<int16_t>(replay, record + regs->second[r]);
      }
    }
    current_[record] = sample;
    record = readStart<uint32_t>(replay, record + addresses_.next);
  }
}

SoftSpriteTrack::Counts SoftSpriteTrack::inputs(float t,
                                                std::vector<Core::SectionReplay::Input> &out) const {
  Counts counts;
  for (const auto &[record, to] : current_) {
    const auto from = previous_.find(record);
    if (from == previous_.end() || from->second.type != to.type ||
        from->second.update != to.update || from->second.vector != to.vector ||
        to.life > from->second.life) {
      ++counts.unpaired;
      continue;
    }
    ++counts.paired;
    const Sample &was = from->second;
    if (was.position != to.position) {
      out.push_back(
          replayInput(record + addresses_.position, lerp(was.position, to.position, t)));
    }
    if (const auto regs = regs_.find(to.type); regs != regs_.end()) {
      for (std::size_t r = 0; r < regs->second.size(); ++r) {
        if (was.regs[r] != to.regs[r]) {
          out.push_back(replayInput(record + regs->second[r],
                                    lerpShort(was.regs[r], to.regs[r], t)));
        }
      }
    }
  }
  return counts;
}

} // namespace z3d::app
