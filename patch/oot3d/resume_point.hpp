// Where Link stands, to start a file from: in the file (resume_point.cpp), and in a play kept over
// a boot (kept_play.cpp).
#pragma once

#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The record, kept in the saved block's unused bytes; zero when none.
struct ResumeRecord {
  uint8_t marker;
  uint8_t scene;
  uint8_t room;
  uint8_t check;
  int16_t entrance;
  // The file's save count as Sram_WriteSave leaves it: a file saved since without a record (the
  // option off, another build, the game itself) no longer matches.
  uint16_t saveCount;
  int16_t pos[3];
  int16_t yaw;
};
static_assert(sizeof(ResumeRecord) == kSaveResumeRecordSize);

// Where to put Link back from this play state: where he stands on the scene's own floor, else the
// point a void out in this room returns him to; false where neither holds. `withReturn`: the point
// a grotto's and a fairy fountain's exits go back to is kept too, so those scenes hold.
bool placeOf(void *play, ResumeRecord &record, bool withReturn);

// The next play starts there, the respawn cleared before.
void startAt(const ResumeRecord &record);

} // namespace z3dmods::oot3d
