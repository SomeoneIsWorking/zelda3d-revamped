#include "imaging/message_edits.hpp"

#include <array>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <stdexcept>

namespace z3d::setup {
namespace {

// The tables' expressions are Python's: these begin and end the message, and let a dot stand for a
// line break.
constexpr std::string_view kDotAll = "(?s)";
constexpr std::string_view kSpecial = "\\^$.|?*+()[]{}";

struct Pattern {
  std::string text;
  bool plain = true;
};

// The expression as ECMAScript has it; `plain` when it is only text, given without its escapes.
Pattern pattern(std::string_view python) {
  const bool dotAll = python.starts_with(kDotAll);
  python.remove_prefix(dotAll ? kDotAll.size() : 0);
  Pattern out{.text = {}, .plain = !dotAll};
  std::string text;
  for (size_t at = 0; at < python.size(); ++at) {
    const char sign = python[at];
    if (sign != '\\') {
      out.plain = out.plain && kSpecial.find(sign) == std::string_view::npos;
      out.text += sign == '.' && dotAll ? std::string("[\\s\\S]") : std::string(1, sign);
      text += sign;
      continue;
    }
    const char escaped = python.at(++at);
    if (escaped == 'A' || escaped == 'Z') {
      out.plain = false;
      out.text += escaped == 'A' ? '^' : '$';
    } else if (std::isalnum(static_cast<unsigned char>(escaped)) != 0) {
      out.plain = false;
      out.text += {'\\', escaped};
    } else {
      if (kSpecial.find(escaped) != std::string_view::npos) {
        out.text += '\\';
      }
      out.text += escaped;
      text += escaped;
    }
  }
  if (out.plain) {
    out.text = text;
  }
  return out;
}

std::set<std::string, std::less<>> names(const json::Value &value) {
  std::set<std::string, std::less<>> out;
  for (const json::Value &name : json::array(value)) {
    out.insert(json::string(name));
  }
  return out;
}

} // namespace

MessageEdits::MessageEdits(const json::Value &edits) {
  for (const json::Value &entry : json::array(edits)) {
    Edit &edit = edits_.emplace_back();
    edit.find = json::string(json::at(entry, "find"));
    Pattern found = pattern(edit.find);
    if (found.plain) {
      edit.text = std::move(found.text);
    } else {
      edit.expression.emplace(found.text, std::regex::ECMAScript | std::regex::optimize);
    }
    edit.put.emplace_back();
    const std::string &put = json::string(json::at(entry, "put"));
    for (size_t at = 0; at < put.size(); ++at) {
      if (put[at] != '\\') {
        edit.put.back().text += put[at];
        continue;
      }
      const char group = put.at(++at);
      if (group < '1' || group > '9') {
        throw std::runtime_error("an edit puts something other than a group after a backslash");
      }
      edit.put.push_back({.group = static_cast<size_t>(group - '0'), .text = {}});
    }
    if (const json::Value *only = entry.find("only")) {
      edit.only = names(*only);
    }
    if (const json::Value *except = entry.find("except")) {
      edit.except = names(*except);
    }
  }
}

void MessageEdits::replace(Edit &edit, std::string &markup) {
  std::string out;
  size_t done = 0;
  const auto put = [&](size_t at, size_t size, const auto &group) {
    out.append(markup, done, at - done);
    for (size_t piece = 0; piece < edit.put.size(); ++piece) {
      if (piece > 0) {
        out += group(edit.put[piece].group);
      }
      out += edit.put[piece].text;
    }
    done = at + size;
    edit.used = true;
  };
  if (edit.expression) {
    for (auto match = std::sregex_iterator(markup.begin(), markup.end(), *edit.expression);
         match != std::sregex_iterator(); ++match) {
      put(static_cast<size_t>(match->position()), static_cast<size_t>(match->length()),
          [&match](size_t group) {
            return match->str(group);
          });
    }
  } else {
    for (size_t at = markup.find(edit.text); at != std::string::npos;
         at = markup.find(edit.text, done)) {
      put(at, edit.text.size(), [](size_t) -> std::string {
        throw std::runtime_error("an edit puts a group its expression does not have");
      });
    }
  }
  if (done > 0) {
    out.append(markup, done);
    markup = std::move(out);
  }
}

std::string MessageEdits::apply(uint32_t number, std::string markup) {
  std::array<char, 9> name{};
  std::snprintf(name.data(), name.size(), "%04X", number);
  for (Edit &edit : edits_) {
    if (!edit.except.contains(name.data()) && (!edit.only || edit.only->contains(name.data()))) {
      replace(edit, markup);
    }
  }
  return markup;
}

void MessageEdits::check() const {
  for (const Edit &edit : edits_) {
    if (!edit.used) {
      throw std::runtime_error("the edit \"" + edit.find + "\" changes no message");
    }
  }
}

} // namespace z3d::setup
