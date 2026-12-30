// The play under way kept over a boot of its game, for the options a game reads only as it boots
// (the language, the stairs' files): the patch hands over the file as a save now would write it and
// where Link stands (patch/<game>/kept_play.cpp), the game boots again out of sight, and from its
// title the patch goes back there. Nothing of it touches the player's card.
#pragma once

#include "debug_tools.hpp"
#include "link_fields.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace z3d::app {

class Emulator;
class GameWindow;

class PlayKeeper {
public:
  // What goes over, as the patch left it.
  struct Kept {
    std::vector<uint8_t> file;
    std::vector<uint8_t> place;
  };
  // A game whose patch keeps no play answers Nowhere: it boots at its title.
  PlayKeeper(Emulator &emulator, const DebugTools &debug, const std::filesystem::path &manifest);

  enum class Answer : uint8_t {
    // A cutscene, a fight or the like holds it: asked again after a while.
    Later,
    // No file is loaded: there is no play to keep.
    Nowhere,
    Kept,
  };
  // For each frame a boot waits.
  [[nodiscard]] Answer ask();
  // After ask() said Kept.
  [[nodiscard]] Kept take();

  // From the boot's first frame until the play goes on; false when it did not, and the game is
  // where a boot leaves it.
  bool goBack(const Kept &kept, const GameWindow &window);

private:
  bool request(const LinkFields &link, DebugAsk what);

  Emulator &emulator_;
  const DebugTools &debug_;
  std::optional<LinkFields> link_;
  uint32_t sinceAsked_ = 0;
  Kept kept_;
};

// A boot nobody sees or hears, as fast as it runs: from before its Emulator is made until shown().
class UnseenBoot {
public:
  UnseenBoot();
  ~UnseenBoot();
  UnseenBoot(const UnseenBoot &) = delete;
  UnseenBoot &operator=(const UnseenBoot &) = delete;
  UnseenBoot(UnseenBoot &&) = delete;
  UnseenBoot &operator=(UnseenBoot &&) = delete;

  void shown(Emulator &emulator);

private:
  void restore();

  bool unseen_ = true;
  double frameLimit_;
  bool vsync_;
  int sink_;
};

} // namespace z3d::app
