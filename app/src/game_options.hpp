// One game's options: the installed patch's switches (its z3d-options.json: the guest address of
// the patch's options block and one byte per switch, tools/z3dmods/options.py) and the app's own
// (layout, custom textures, the HUD's size and opacity). The player's choices are kept per game and
// written into the guest.
#pragma once

#include "app_config.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::app {

class Emulator;
class PadInput;

struct Option {
  std::string id;
  std::string label;
  // The options menu's tab it is listed in, and the submenu of it, or empty for the tab itself.
  std::string category;
  std::string group;
  // What the value picks from; a switch has "Off" and "On".
  std::vector<std::string> choices;
  uint8_t value = 0;
  // An app option on the pad (mouse_scale, gyro_aim, gyro_scale, gyro_invert,
  // first_person_invert); empty for the others.
  std::string pad;
  // What each choice is, for an option that picks a scale (mouse_scale, gyro_scale); empty for a
  // switch.
  std::vector<double> scales;
  // Folders of replacement game files: choice n + 1 layers in the nth, choice 0 none; empty for
  // the others.
  std::vector<std::string> layers;
  // An app switch's owner (frame_interpolation, ocarina_microphone); empty for the others.
  std::string app;
  // Kept at the set's default: not listed, and no choice of it is kept or read (options.py).
  bool hidden = false;
};

// How our play HUD is drawn: its elements' size about their nearest corner of the top screen, and
// their opacity.
struct HudLook {
  float size = 1.0F;
  float opacity = 1.0F;
};

class GameOptions {
public:
  struct Files {
    // The patch's z3d-options.json; it may not exist (a game without our patch).
    std::filesystem::path manifest;
    // The player's choices; an empty path keeps the defaults and saves nothing (the tools).
    std::filesystem::path stored;
  };
  GameOptions(const GameSetup &setup, const Files &files);

  [[nodiscard]] const std::vector<Option> &items() const {
    return items_;
  }
  enum class Step : int8_t { Previous = -1, Next = 1 };
  // Steps item `index` to that choice, round from either end, and saves.
  void step(size_t index, Step step);
  // False for an unknown id or a value outside its choices.
  [[nodiscard]] bool set(std::string_view id, uint8_t value);

  // The guest address of the patch's options block, where its own pages start; 0 without a patch.
  [[nodiscard]] uint32_t blockAddress() const {
    return address_;
  }
  // The setup to boot with: the set's, with the app's own options applied.
  [[nodiscard]] GameSetup setup() const;
  [[nodiscard]] HudLook hudLook() const;
  // Whether the game's picture takes the window's shape (screen_view.hpp), else its own 5:3.
  [[nodiscard]] bool fillsScreen() const;
  // The name of option `id`'s choice; empty for an option the game does not have.
  [[nodiscard]] std::string_view choice(std::string_view id) const;
  // Whether the player wants the game's in-betweens (frame_interpolation.hpp); false for a game
  // without the switch.
  [[nodiscard]] bool frameInterpolation() const;
  // How many times the console's speed fast-forward runs the game at (fast_forward.hpp); 1 with it
  // off.
  [[nodiscard]] double fastForward() const;
  // Whether the app listens for the ocarina's songs in the microphone (ocarina_listener.hpp).
  [[nodiscard]] bool ocarinaMicrophone() const;
  // Writes the patch's switches into the running game's options block and sets the pad's.
  void apply(Emulator &emulator, PadInput &pad) const;

private:
  void save() const;
  // Whether the app switch of that owner is on.
  [[nodiscard]] bool appSwitch(std::string_view owner) const;

  GameSetup setup_;
  std::filesystem::path stored_;
  uint32_t address_ = 0;
  // The manifest's switches first, in its order, then layout, the HUD's look and textures.
  std::vector<Option> items_;
  // How many of the first are the patch's, a byte each of its block.
  size_t blockCount_ = 0;
};

} // namespace z3d::app
