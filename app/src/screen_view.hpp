// The picture in the window's own shape, wide or tall: the app tells the running game's patch how
// much of the plane around the top screen's 400x240 the window can show ("view" of the link block,
// tools/z3dmods/slot_link.py), and shows the game's picture as wide or as tall as the patch says it
// drew it ("view_drawn"). The game's buffers stay the size they are: the patch squeezes the wider
// view into them and the window spreads it again, so a pixel of the window sees no stretched thing
// and no shape costs more to draw (docs/plans/0114). What the patch puts in the view's corners is
// pressed where it is, which the game's own touch screen has no pixels for: "stylus". A game whose
// patch says nothing, or is out, is shown at its own 5:3.
#pragma once

#include "emulator.hpp"
#include "game_screens.hpp"

#include <cstdint>
#include <filesystem>

namespace z3d::app {

class GameOptions;
class GameWindow;
class ModSwap;

class ScreenView {
public:
  // `mods` says whether the patch is in. Without the fields in `manifest`'s "link" the game keeps
  // its own shape.
  ScreenView(GameWindow &window, Emulator &emulator, const GameOptions &options,
             const ModSwap &mods, const std::filesystem::path &manifest);

private:
  // Guest addresses: two floats, four floats, two floats and two floats.
  struct Fields {
    uint32_t view = 0;
    uint32_t safe = 0;
    uint32_t drawn = 0;
    uint32_t stylus = 0;
  };

  void update(const Fields &fields);
  // The view of the picture on the screen now, the one before if the game has drawn none yet.
  [[nodiscard]] ViewSize drawn(const Fields &fields) const;
  void ask(const Fields &fields);

  GameWindow &window_;
  Emulator &emulator_;
  const GameOptions &options_;
  const ModSwap &mods_;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
