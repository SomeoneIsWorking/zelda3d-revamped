// GMSG, MM3D's message file (decomp/mm3d docs/message.md): a table of messages and their text, and
// the text as markup.
//
// Markup is the text with each control code as `{XX}` or `{XX:<argument>,<argument>}` in hex and a
// line break (code 0x01) as a newline. A code is 0x7F, a zero where that leaves the next byte on an
// odd offset, then the code and its arguments as 16-bit words.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup::gmsg {

// Both throw for text that does not read: bytes that are not UTF-8, a code cut short, a code with
// the wrong count of arguments. Some of the game's own messages do not.
[[nodiscard]] std::string toMarkup(View text);
[[nodiscard]] Bytes fromMarkup(std::string_view markup);

struct Message {
  uint16_t number = 0;
  // The entry's bytes after the number, their meaning in the decomp's doc.
  std::array<uint8_t, 10> rest{};
  Bytes text;
};

struct Messages {
  uint32_t version = 0;
  uint32_t unknown = 0;
  // In the file's order, their numbers rising.
  std::vector<Message> entries;

  static Messages parse(View data);
  [[nodiscard]] Bytes build() const;
};

} // namespace z3d::setup::gmsg
