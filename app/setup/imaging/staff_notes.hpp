// The notes on the staff of a song played in Majora's Mask's text box. The game draws each from the
// cell of its prompt sheet that "press L" and the like have in a text, and those show what the
// button does in play. They get cells of their own here (sets/hud/mm3d-usa-rev1.json, "note l").
#pragma once

#include "base/bytes.hpp"

namespace z3d::setup {

// The archive with the note's layout.
inline constexpr const char *kStaffNotesArchive = "layout/Joker.Main.gar";

// That archive, its notes taken from the cells of their own; throws for another game's.
[[nodiscard]] Bytes withStaffNotes(Bytes archive);

} // namespace z3d::setup
