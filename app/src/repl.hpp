#pragma once

#include <istream>
#include <ostream>
#include <string>

namespace z3d::app {

class DebugTools;
class Emulator;
class FrameInterpolation;
class GameWindow;
class GameOptions;
class ModSwap;
class MouseAim;
class PadInput;

// Line commands on stdin, one reply line each: "ok [value]" or "err <reason>".
//   run <frames> | input <hex NativeButton mask> | stick <x> <y> | r <va> <size> | w <va> <hex>
//   savestate <file> | loadstate <file> | shot <file> | frames | quit
//   watch <va> <size> | unwatch | hits (address:size:value:pc:lr per write, hex)
//   option <id> <value> (a game option, game_options.hpp)
//   touch <x> <y> | touch off (the stylus on the 320x240 touch screen)
//   mouse <dx> <dy> (mouse counts for the aim, mouse_aim.hpp)
//   patch on|off | textures on|off (mod_swap.hpp)
//   interp off|census|probe | interp report (frame_interpolation.hpp)
//   debug file <0..2> (loads that file from the title, as file select does; `debug state` says
//   ready once it plays) debug state | debug warp <entrance> | debug refill | debug time <clock>
//   <day> (the Debug menu's asks, debug_tools.hpp; refused as the menu refuses them)
class Repl {
public:
  // `stick` values are signed 16-bit, y growing downward.
  Repl(Emulator &emulator, GameWindow &window, PadInput &pad, GameOptions &options, ModSwap &mods,
       MouseAim &aim, FrameInterpolation &interpolation, DebugTools &debug)
      : emulator_(emulator), window_(window), pad_(pad), options_(options), mods_(mods), aim_(aim),
        interpolation_(interpolation), debug_(debug) {
  }

  void serve(std::istream &in, std::ostream &out);
  // Returns the reply; `quit` ends serve().
  std::string execute(const std::string &line);

private:
  Emulator &emulator_;
  GameWindow &window_;
  PadInput &pad_;
  GameOptions &options_;
  ModSwap &mods_;
  MouseAim &aim_;
  FrameInterpolation &interpolation_;
  DebugTools &debug_;
  bool done_ = false;
};

} // namespace z3d::app
