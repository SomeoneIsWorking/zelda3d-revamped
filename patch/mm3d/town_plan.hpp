// Clock Town as one place (docs/plans/0176-area-changes.md): where each section lies on one plan,
// South's own, and the lines across the passages where one section goes over into the next. The
// stairs and floors of a passage are in both its sections, and lie on each other there; only the
// Laundry Pool's place is made up. Read by the patch, and by the setup, which splits the sections'
// models along the lines (app/setup/models/seams).
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d::town {

struct Offset {
  float x, y, z;
};

struct Section {
  const char *room; // its room's file
  Offset offset;    // what takes a place in it onto the plan
};

// By entrance scene, from the first.
inline constexpr uint32_t kFirstSection = 0x69;
inline constexpr uint32_t kSectionShift = 9;
inline constexpr Section kSections[] = {
    {"scenes/z2_town_0_info.zsi", {287.42F, 0.0F, -360.0F}},    // East
    {"scenes/z2_ichiba_0_info.zsi", {-203.616F, 0.0F, 0.0F}},   // West
    {"scenes/z2_backtown_0_info.zsi", {-21.0F, 0.0F, -653.0F}}, // North
    {"scenes/z2_clocktower_0_info.zsi", {0.0F, 0.0F, 0.0F}},    // South
    {"scenes/z2_alley_0_info.zsi",
     {-80.0F, 0.0F, 285.0F}}, // the Laundry Pool, its mouth on South's wall
};
inline constexpr uint32_t kSectionCount = sizeof(kSections) / sizeof(kSections[0]);

enum class Axis : uint8_t { X, Z };

struct Passage {
  uint16_t entrance; // the exit's
  Axis axis;
  int8_t way;     // the sign of the way out
  int16_t line;   // on the plan; past it the next section takes over
  int16_t middle; // of the way, across it
  // Where the picture changes over, if not at the line; of a pair the first's counts.
  int16_t picture = INT16_MIN;
};

// In pairs, there and back.
inline constexpr Passage kPassages[] = {
    {0xD620, Axis::Z, -1, -2150, -281}, // South to North
    {0xD840, Axis::Z, 1, -2150, -281},
    // South to East, by the stairs (town_ground.cpp); both models have the same corners round the
    // passage at 611.
    {0xD230, Axis::X, 1, 450, -1117, 611},
    {0xD820, Axis::X, -1, 446, -1117},
    {0xD210, Axis::X, 1, 800, -187}, // South to East, below
    {0xD870, Axis::X, -1, 800, -120},
    {0xD420, Axis::X, -1, -1304, -1100}, // South to West, by the stairs
    {0xD830, Axis::X, 1, -1304, -1100},
    {0xD410, Axis::X, -1, -1085, -100}, // South to West, below
    {0xD850, Axis::X, 1, -1085, -100},
    // South to the Laundry Pool, in front of the end wall beside its mouth at -1200.
    {0xDA00, Axis::X, -1, -1185, 680, -1199},
    {0xD860, Axis::X, 1, -1180, 680},
    {0xD250, Axis::X, 1, 960, -2437}, // North to East
    {0xD610, Axis::X, -1, 960, -2437},
};

// The same passage the other way.
constexpr const Passage &back(const Passage &passage) {
  return kPassages[static_cast<uint32_t>(&passage - kPassages) ^ 1U];
}

constexpr bool sameSection(uint16_t a, uint16_t b) {
  return a >> kSectionShift == b >> kSectionShift;
}

// Whether a passage leaves the section of `from`.
constexpr bool joins(const Passage &passage, uint16_t from) {
  return sameSection(back(passage).entrance, from);
}

// Which of a section's exits on one side share the line out between them: all of them, or those
// into one section.
enum class Exits : uint8_t { All, IntoOne };

// Where the picture of the section a passage leaves ends: one line for both ways through, and half
// way to the next exit, since a section's model goes on far past its own walls with a copy of what
// stands there.
struct Seam {
  Axis axis;
  float line;
  float low;
  float high;
};

constexpr Seam seamOf(const Passage &passage, Exits exits) {
  const Passage &pair = kPassages[static_cast<uint32_t>(&passage - kPassages) & ~1U];
  const uint16_t section = back(passage).entrance;
  const int16_t at = pair.picture != INT16_MIN ? pair.picture : pair.line;
  Seam seam{pair.axis, static_cast<float>(at), -__builtin_inff(), __builtin_inff()};
  for (const Passage &other : kPassages) {
    const bool shares = exits == Exits::All || sameSection(other.entrance, passage.entrance);
    if (!shares || !joins(other, section) || other.axis != passage.axis ||
        other.way != passage.way) {
      continue;
    }
    const float half = static_cast<float>(other.middle + passage.middle) / 2;
    if (other.middle < passage.middle && half > seam.low) {
      seam.low = half;
    } else if (other.middle > passage.middle && half < seam.high) {
      seam.high = half;
    }
  }
  return seam;
}

} // namespace z3dmods::mm3d::town
