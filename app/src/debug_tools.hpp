// The options menu's Debug category over a running game (docs/app.md "Debug"): the warp's places
// and the times from the install's manifest ("debug", tools/z3dmods/debug_places.py), asked of the
// patch through the link block (tools/z3dmods/slot_link.py: debug_state, debug_ask, debug_value),
// which carries them out in the game's play update and says each update whether it can
// (patch/<game>/debug_tools.cpp); and one saved state of the emulator per game, kept beside the
// player's options.
#pragma once

#include "link_fields.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::app {

class Emulator;

// In slot_link.py's DEBUG_STATES order.
enum class DebugState : uint8_t { NotInPlay, Ready, Cutscene, SceneChange, Busy, Down };
// In slot_link.py's DEBUG_ASKS order.
// Keep and Return are kept_play.hpp's.
enum class DebugAsk : uint8_t { None, Warp, Refill, Time, File, Keep, Return };

struct DebugPlace {
  std::string name;
  uint16_t entrance = 0;
};

struct DebugArea {
  std::string name;
  std::vector<DebugPlace> places;
};

struct DebugTime {
  std::string label;
  // The game's clock value; the day, 0 to keep the file's.
  uint16_t clock = 0;
  uint16_t day = 0;
};

class DebugTools {
public:
  struct Files {
    // May lack "debug" or "link" (a patch without them): the warp, refill and time are then not
    // offered.
    std::filesystem::path manifest;
    // Where the saved state is kept.
    std::filesystem::path state;
    // The game goes on from a run that had used them (suspended_game.hpp).
    bool used = false;
  };
  DebugTools(Emulator &emulator, Files files);

  [[nodiscard]] bool asks() const {
    return link_.has_value();
  }
  [[nodiscard]] const std::vector<DebugArea> &areas() const {
    return areas_;
  }
  [[nodiscard]] const std::vector<DebugTime> &times() const {
    return times_;
  }

  // What the patch's last play update found.
  [[nodiscard]] DebugState state() const;
  // Why an ask is refused in `state` ("a cutscene is playing"), for the menu; empty when it is not.
  [[nodiscard]] static std::string_view refusal(DebugState state);

  // Each asks the patch for its next play update; false, and nothing asked, when the state
  // refuses it.
  bool warp(const DebugPlace &place);
  bool refill();
  bool setTime(const DebugTime &time);
  // Loads file `number` (from 0) through the game's own file select code, for the tools: asked of
  // the title, false while a file is loaded. The patch does it in the title's next update.
  bool loadFile(uint16_t number);

  // The saved state: when it was saved ("12-08 22:14"), or nothing.
  [[nodiscard]] std::optional<std::string> savedState() const;
  bool saveState();
  // False when none is saved, it was made by another set, or the core refuses it.
  bool loadState();
  // How many asks and loaded states there were: the game is no longer only the player's doing.
  [[nodiscard]] uint32_t uses() const {
    return uses_;
  }

private:
  bool ask(DebugAsk what, uint16_t first, uint16_t second);
  bool send(DebugAsk what, uint16_t first, uint16_t second);

  Emulator &emulator_;
  std::optional<LinkFields> link_;
  std::vector<DebugArea> areas_;
  std::vector<DebugTime> times_;
  std::filesystem::path stateFile_;
  // The set's inputs digest (set_inputs.py): a state from another set is not loaded.
  std::string inputs_;
  uint32_t uses_ = 0;
};

} // namespace z3d::app
