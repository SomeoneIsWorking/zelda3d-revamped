// A real keyboard on the one a game draws for a new file's name: while it is up, what is typed goes
// to the game's patch a character an update (patch/oot3d/typed_name.cpp), and the letters' keys
// press nothing else. The pad, the mouse and the fingers use the game's keys as they lie.
#pragma once

#include "emulator.hpp"
#include "link_fields.hpp"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <optional>

union SDL_Event;

namespace z3d::app {

class GameWindow;
class PadInput;
class TypedText;

// What the game takes, in the order of tools/z3dmods/slot_link.py's NAME_ENTRIES: letters, or Enter
// and Escape alone for a question about the name.
enum class NameEntry : uint8_t { None, Letters, Answer };

class TypedName {
public:
  // Does nothing without "name_entry" in the manifest's link.
  TypedName(Emulator &emulator, GameWindow &window, PadInput &pad,
            const std::filesystem::path &manifest);
  ~TypedName();
  TypedName(const TypedName &) = delete;
  TypedName &operator=(const TypedName &) = delete;
  TypedName(TypedName &&) = delete;
  TypedName &operator=(TypedName &&) = delete;

private:
  void update();
  void enter(NameEntry entry);
  void typed(const SDL_Event &event);

  Emulator &emulator_;
  GameWindow &window_;
  PadInput &pad_;
  std::optional<LinkFields> link_;
  NameEntry entry_ = NameEntry::None;
  std::unique_ptr<TypedText> text_;
  // Typed and not taken yet, in UTF-16.
  std::deque<uint16_t> waiting_;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
