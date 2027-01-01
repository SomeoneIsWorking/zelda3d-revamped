// A model made from a file (CMB), with the triangles on one side of a line no longer drawn.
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

// What cutting changed in a model's indices, to be put back; the list grows with what is cut. The
// model draws from a copy of its file's, filled some time after the model is made: the
// file is cut before that, and both from then on.
struct Cuts {
  struct Triangle {
    uint32_t at; // in bytes, into the indices
    uint16_t second, third;
    bool wide; // 16 bits each, or 8
  };
  Triangle *triangles;
  uint8_t *file;
  uint8_t *copy; // none before the model is made
  uint32_t taken;
  uint32_t room;
};

// Begins the list for a model's file; false without memory for it.
bool startCuts(Cuts &cuts, uint8_t *cmb);
// Ends it, with what was cut left as it is.
void forget(Cuts &cuts);
uint8_t *drawnIndices(const void *model);

// Cuts a side off a model of `cmb`.
void cutModel(const uint8_t *cmb, const Side &side, Cuts &cuts);
void putBack(Cuts &cuts);

} // namespace z3dmods::mm3d
