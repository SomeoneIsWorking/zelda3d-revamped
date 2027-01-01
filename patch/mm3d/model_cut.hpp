// A model's file (CMB) with the triangles on one side of a line no longer drawn.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

enum class Reach : uint8_t {
  Whole, // a triangle all past the line
  Any    // one with a corner past it
};

// In the model's own coordinates: past `line` along an axis (0 or 2), toward `way`, its middle
// between two places across it.
struct Side {
  uint32_t axis;
  float way;
  float line;
  float low;
  float high;
  Reach reach;
};

// What cutting changed, to be put back; `taken` past `room` is not kept and not cut.
struct Cuts {
  struct Triangle {
    void *indices;
    uint16_t second, third;
    bool wide; // 16 bits each, or 8
  };
  Triangle *triangles;
  uint32_t taken;
  uint32_t room;
};

// Cuts a side off; with `cuts`, as many triangles as it has room for.
void cutModel(uint8_t *cmb, const Side &side, Cuts *cuts);
void putBack(Cuts &cuts);

} // namespace z3dmods::mm3d
