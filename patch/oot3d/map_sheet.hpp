// The Map tab's overworld map (issue 0060): the game's own picture of it, cut a little at each edge
// to fill the panel, in place of the map screen's own quad, which would run past the panel.
#pragma once

#include "menu_layout.hpp"

namespace z3dmods::oot3d {

// The part of the picture shown, in its own pixels, which are the touch screen's: inside its torn
// sides, and as many rows as the panel holds at that width, from above Death Mountain's mark
// (row 24) to below Lake Hylia's (165) with the cursor round either.
inline constexpr float kMapShownLeft = 1.0F;
inline constexpr float kMapShownRight = 317.0F;
inline constexpr float kMapShownTop = 13.0F;
inline constexpr float kMapShownBottom = 178.5F;

class MapSheet {
public:
  // With the pause screens: the layout made before is gone with their memory.
  void forget() {
    built_ = false;
  }
  // Draws the part shown at `alpha`, in its place on the touch screen.
  void draw(float alpha);

private:
  MenuLayout layout_;
  bool built_ = false;
};

} // namespace z3dmods::oot3d
