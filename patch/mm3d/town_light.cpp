#include "town_light.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

constexpr uint32_t kMostLights = 32; // the sections have 29
constexpr int32_t kUpdates = 45;     // a second and a half
constexpr uint32_t kFogNearBits = 0x3FF;
// Of a light's triples, the two that are directions, signed.
constexpr uint32_t kToLight1 = 6;
constexpr uint32_t kToLight2 = 12;
constexpr uint32_t kTriple = 3;

using Lights = uint8_t[kMostLights * kSceneLightSize];

alignas(uint32_t) Lights from;  // as they were at the line
alignas(uint32_t) Lights shown; // the game's list on the way
const uint8_t *to = nullptr; // the section's own; none when nothing is on its way
int32_t count = 0;
int32_t updates = 0;

const uint8_t *listOf(const void *play) {
  return guest::read<const uint8_t *>(play, kPlayLights);
}

int32_t between(int32_t a, int32_t b) {
  return a + (b - a) * updates / kUpdates;
}

void mixFloat(uint32_t at, uint32_t offset) {
  const auto a = guest::read<float>(from + at, offset);
  const auto b = guest::read<float>(to + at, offset);
  guest::write(shown + at, offset,
               a + (b - a) * static_cast<float>(updates) / static_cast<float>(kUpdates));
}

void mix(uint32_t at) {
  for (uint32_t i = 0; i < kSceneLightTriples; ++i) {
    const bool direction =
        (i >= kToLight1 && i < kToLight1 + kTriple) || (i >= kToLight2 && i < kToLight2 + kTriple);
    const uint8_t a = from[at + i];
    const uint8_t b = to[at + i];
    shown[at + i] = static_cast<uint8_t>(
        direction ? between(static_cast<int8_t>(a), static_cast<int8_t>(b)) : between(a, b));
  }
  const auto a = guest::read<uint16_t>(from + at, kSceneLightFogNear);
  const auto b = guest::read<uint16_t>(to + at, kSceneLightFogNear);
  const int32_t near = between(static_cast<int32_t>(a & kFogNearBits),
                               static_cast<int32_t>(b & kFogNearBits));
  guest::write(shown + at, kSceneLightFogNear,
               static_cast<uint16_t>((b & ~kFogNearBits) | static_cast<uint32_t>(near)));
  mixFloat(at, kSceneLightFogFar);
  mixFloat(at, kSceneLightZFar);
}

} // namespace

void leaveTownLight(void *play) {
  count = guest::read<uint8_t>(play, kPlayLightCount);
  const uint8_t *const list = listOf(play);
  for (uint32_t i = 0; i < static_cast<uint32_t>(count) * kSceneLightSize && i < sizeof(from); ++i) {
    from[i] = list[i];
  }
}

void enterTownLight(void *play) {
  to = nullptr;
  // Only lists of one make can be mixed, light by light.
  if (count != guest::read<uint8_t>(play, kPlayLightCount) ||
      count > static_cast<int32_t>(kMostLights)) {
    return;
  }
  to = listOf(play);
  updates = 0;
  for (uint32_t i = 0; i < static_cast<uint32_t>(count) * kSceneLightSize; ++i) {
    shown[i] = from[i];
  }
  guest::write<const uint8_t *>(play, kPlayLights, shown);
}

void stepTownLight(void *play) {
  // A scene started since has named its own.
  if (to == nullptr || listOf(play) != shown) {
    to = nullptr;
    return;
  }
  ++updates;
  if (updates >= kUpdates) {
    guest::write(play, kPlayLights, to);
    to = nullptr;
    return;
  }
  for (uint32_t i = 0; i < static_cast<uint32_t>(count); ++i) {
    mix(i * kSceneLightSize);
  }
}

} // namespace z3dmods::mm3d
