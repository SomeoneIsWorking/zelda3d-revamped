// The Notebook tab of the single-screen menus (docs/plans/mm3d-notebook-quest-ui.md, mockups
// notebook-events.png and notebook-schedule.png), drawn over the Bombers' Notebook's screen in
// place of its pages: Events, the quest list and the event under the cursor, and Schedule, the
// people's three days with their events' bars. Y turns between them.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Takes this frame's buttons before the notebook's update reads them: the cursors, Y, and A
// setting the alarm or opening the bar's event; the notebook sees B alone, or every button while
// its own prompt is up.
void updateNotebookMenu(const uint8_t *screen, uint8_t *play);

// The tab, in place of ScheduleScreen_Draw's pages (notebook_screen.cpp).
void drawNotebookMenu(void *manager, const uint8_t *screen);

} // namespace z3dmods::mm3d
