// The interactive loop: the core runs frames at the 3DS's rate until the window is closed, the
// player asks for the title picker, the game's options or a bug report, or the game asks for a
// text; a key or button held from the screen before is let go before the game reads any; the mod
// keys swap the running game's mods (mod_swap.hpp). Frame interpolation is on while it plays when
// the game's option asks for it, and the pacing (ticks, vblanks and the window's flips) and the
// replays' outcomes are logged every kPacingReport. With a record folder, each present's top screen
// is saved there, numbered from 0.
#pragma once

#include "frame_recorder.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <utility>

namespace z3d::app {

class Emulator;
class FrameInterpolation;
class GameOptions;
class GameWindow;
class KeyboardApplet;
class ModSwap;
class PadInput;
class SlotLink;

inline constexpr std::chrono::seconds kPacingReport{10};

class Player {
public:
  Player(Emulator &emulator, GameWindow &window, ModSwap &mods, const GameOptions &options,
         PadInput &pad, SlotLink &link, FrameInterpolation &interpolation,
         const KeyboardApplet &keyboard, std::filesystem::path record)
      : emulator_(emulator), window_(window), mods_(mods), options_(options), pad_(pad),
        link_(link), interpolation_(interpolation), keyboard_(keyboard) {
    if (!record.empty()) {
      recorder_.emplace(std::move(record));
    }
  }

  enum class Left : uint8_t { Closed, Menu, Settings, Report, Keyboard, Boot };
  // Asked after each frame while the game is to boot again: true once it can, which leaves for
  // Boot.
  void setBoots(std::function<bool()> boots) {
    boots_ = std::move(boots);
  }
  // Until the window closes, the menu or the options are asked for (by the player or the game,
  // slot_link.hpp), the game asks for a text (keyboard_applet.hpp), or a bug report (whose frame,
  // both screens, is then the emulator's frame()).
  [[nodiscard]] Left run();

private:
  void swapMods();

  Emulator &emulator_;
  GameWindow &window_;
  ModSwap &mods_;
  const GameOptions &options_;
  PadInput &pad_;
  SlotLink &link_;
  FrameInterpolation &interpolation_;
  const KeyboardApplet &keyboard_;
  std::optional<FrameRecorder> recorder_;
  std::function<bool()> boots_;
};

} // namespace z3d::app
