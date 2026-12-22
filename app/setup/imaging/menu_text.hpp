// Our own messages for the menus the patch draws, from the kit's patch/<game>/menu_text.json: its
// messages in every language, and the parts of the game's own messages those menus show alone (an
// item's name and its description, a song's notes, an event's title). The patch knows each by its
// number (tools/z3dmods/menu_text.py writes them to a header).
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

namespace z3d::setup {

// A file of the game by its path, as the set has it.
using ReadGame = std::function<Bytes(std::string_view)>;

// Messages by their number, as the markup of formats/gmsg.hpp or formats/qm.hpp.
using Markups = std::map<uint32_t, std::string>;

class MenuText {
public:
  // `code` is the game's.
  MenuText(const Kit &kit, std::string_view game, View code, ReadGame read);

  // Whether the game's menus want none.
  [[nodiscard]] bool empty() const;
  // The game's message whose entry bytes after its number ours copy.
  [[nodiscard]] uint32_t like() const;
  // Ours in `language` ("en"), made from the file's messages. `dropped` are the format's codes a
  // part of a message leaves out: colours, and what opens and closes a box.
  [[nodiscard]] Markups messages(std::string_view language, const Markups &file,
                                 std::span<const uint8_t> dropped) const;

private:
  json::Value table_;
  Markups notes_;
  // Each notebook event's number of ours and the game's message with its title.
  std::map<uint32_t, uint32_t> titles_;
};

} // namespace z3d::setup
