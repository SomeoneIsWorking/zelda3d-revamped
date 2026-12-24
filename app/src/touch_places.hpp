// Where a HUD's touch buttons lie: sized in density-independent points for a thumb, from a side of
// the window's safe area and a row of the top screen, so a group stays at the screen's edge and
// clear of what the game draws there (the minimap) on a phone and a tablet alike.
#pragma once

#include "game_screens.hpp"

#include <SDL3/SDL_rect.h>

#include <span>
#include <string>
#include <vector>

namespace z3d::app {

struct TouchPlace {
  // From the right side, else the left.
  bool right = false;
  // The top screen's row the button is placed from; 0 is the safe area's top, 240 its foot.
  float row = 0.0F;
  // The button's middle, in points: inward from the side, and down from the row (up when negative).
  float x = 0.0F;
  float y = 0.0F;
  float size = 0.0F;
};

// { side = "left" | "right", row, middle = [x, y], size } of a manifest; `where` names it in the
// refusal.
[[nodiscard]] TouchPlace parseTouchPlace(const lucent::json::Value &value,
                                         const std::string &where);

class TouchPlaces {
public:
  struct Screen {
    unsigned width = 1;
    unsigned height = 1;
    SDL_FRect safe{};
    // A point in pixels.
    float point = 1.0F;
  };

  void add(const TouchPlace &place) {
    places_.push_back(place);
  }
  // The place's square in window pixels. A group that has less room than it asks for, between its
  // row and the safe area's edge or across the window's half, is drawn smaller as a whole.
  [[nodiscard]] ViewRect box(const TouchPlace &place, const Screen &screen) const;

private:
  std::vector<TouchPlace> places_;
};

} // namespace z3d::app
