// The ocarina's five notes, low to high, by colour: on touch no button plays them, so nothing is
// named on them, in the app's ocarina screen and both games' Songs pages alike.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace z3dmods {

inline constexpr uint32_t kNoteColours[] = {0xF0574A, 0xF5B82E, 0x4FC06A, 0x4A90F0, 0xB56CF0};
inline constexpr size_t kNoteColourCount = sizeof(kNoteColours) / sizeof(kNoteColours[0]);

} // namespace z3dmods
