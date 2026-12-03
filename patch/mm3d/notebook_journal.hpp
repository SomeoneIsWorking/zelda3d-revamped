// The Bombers' Notebook's Journal (docs/plans/mm3d-notebook-quest-ui.md): the game's own notebook
// widgets moved and narrowed into one screen's columns, the list at the left and the event's page
// at the right; Pages puts them back where the game keeps them.
#pragma once

#include "top_touch_screen.hpp"
#include "touch_page.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// Where each page goes and what is drawn. Both pages are on queue 1, drawn once clipped to each
// rect, as its screen's edges clipped it and the title bar covered the list's top.
struct Arrangement {
  PageFrame top;
  PageFrame touch;
  // The entry's rows, stamps and cursor along its steps' line.
  PageFrame steps;
  bool showTop;
  bool showTouch;
  bool titleBar;
  TopRect clips[2];
  uint32_t clipCount;
};

// A widget found by name moved by (dx, dy) and its width scaled by scaleX, from where the game
// keeps it.
struct Nudge {
  const char *name;
  float dx;
  float dy;
  float scaleX;
};

class Journal {
public:
  // The arrangement for the notebook's view, its widgets moved into it.
  const Arrangement &arrange(const uint8_t *screen, uint8_t view);
  // Every widget moved back.
  void restore();
  // A touch on Event Notes' list, which the game does not hit-test, taken from it.
  void readTouch(void *status);
  // Before the notebook's update reads play's buttons: a row clicked is selected, the cursor's
  // row opened as A opens it.
  void takeClick(uint8_t *screen, void *context, const uint8_t *play);

private:
  // A nudged widget, the layout it is worked out in and the place the game gave it.
  struct Target {
    uint8_t *widget;
    void *layout;
    const Nudge *nudge;
    float x;
    float y;
    float scaleX;
    bool events;
    bool placed;
  };
  // The rows, the cursor, the event's page and the person's page.
  static constexpr size_t kCapacity = 160;

  void find(const uint8_t *screen);
  void add(void *layout, const Nudge *nudges, size_t count, bool events);
  static bool place(Target &target);
  static bool putBack(Target &target);
  static void calcIf(void *layout, bool moved);

  Target targets_[kCapacity] = {};
  size_t count_ = 0;
  bool events_ = false;
  bool held_ = false;
  bool clicked_ = false;
  float clickY_ = 0.0F;
};

} // namespace z3dmods::mm3d
