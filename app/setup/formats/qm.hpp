// QM, OoT3D's message file (decomp/oot3d docs/message.md, "The message file"): a table of messages,
// each with its text in up to nine languages, and the text as markup.
//
// Markup is the text with each control code as `{XX}` or `{XX:<argument bytes>}` in hex and a line
// break (code 0x1C) as a newline, so an edit table reads like the message.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup::qm {

// Both throw for text that does not read: bytes that are not UTF-8, a code cut short, a code with
// the wrong count of arguments.
[[nodiscard]] std::string toMarkup(View text);
[[nodiscard]] Bytes fromMarkup(std::string_view markup);

struct Message {
  uint32_t number = 0;
  // The entry's header, its meaning in the decomp's doc.
  std::array<uint32_t, 5> words{};
  // By language, 0 to 8; a language without text is absent.
  std::map<int, Bytes> texts;
};

struct Messages {
  uint32_t version = 0;
  // In the file's order, their numbers rising.
  std::vector<Message> entries;

  static Messages parse(View data);
  [[nodiscard]] Bytes build() const;
};

} // namespace z3d::setup::qm
