// The notebook as the N64 game has it (docs/plans/0170-all-of-the-n64-games-ui.md): a page of cream
// paper with a row for each person, the three days across, and a white box that tells of what the
// cursor is on. Drawn in place of the Schedule view while the menus are the N64 games' room.
#pragma once

#include "menu_canvas.hpp"
#include "menu_pointer.hpp"
#include "notebook_data.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The rows over the box.
inline constexpr uint32_t kNotePageRows = 5;
// The cursor on the person's face rather than on one of their marks.
inline constexpr int32_t kOnFace = -1;

struct NotePageView {
  const uint32_t *people;
  uint32_t count;
  // The first row's person and the cursor's, by their place in `people`, and the cursor's bar.
  uint32_t top;
  uint32_t person;
  int32_t bar;
  // Counts frames, for the cursor's line, which pulses.
  uint32_t frame;
};

void drawNotePage(MenuCanvas &canvas, const NotePageView &view);

// What lies under a click: a row's place from the top one, and its bar or kOnFace; false for none.
struct NotePagePlace {
  uint32_t row;
  int32_t bar;
};
bool notePageAt(const MenuPoint &at, const NotePageView &view, NotePagePlace &out);

} // namespace z3dmods::mm3d
