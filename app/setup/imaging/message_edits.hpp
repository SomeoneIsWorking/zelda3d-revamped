// The edits that reword a game's messages (text.hpp, "messages"): each a regular expression and
// what to put, over the messages' markup.
#pragma once

#include "base/json.hpp"

#include <cstdint>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup {

class MessageEdits {
public:
  explicit MessageEdits(const json::Value &edits);

  // The message with every edit that is for it made, in order.
  [[nodiscard]] std::string apply(uint32_t number, std::string markup);
  // Throws when an edit has changed no message.
  void check() const;

private:
  struct Edit {
    std::string find;
    // What `find` stands for when it is plain text; else the expression.
    std::string text;
    std::optional<std::regex> expression;
    // What to put: text, each piece but the first after a group's.
    struct Piece {
      size_t group = 0;
      std::string text;
    };
    std::vector<Piece> put;
    std::optional<std::set<std::string, std::less<>>> only;
    std::set<std::string, std::less<>> except;
    bool used = false;
  };
  static void replace(Edit &edit, std::string &markup);

  std::vector<Edit> edits_;
};

} // namespace z3d::setup
